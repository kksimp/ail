"""macshare clean: a project frees disk space by deleting files it listed as its own, and only when every check passes.

    clean --project P --own PATH --rebuild TEXT   list a file or folder your project made; TEXT: how to get it back
    clean --project P                             dry run: what P has listed, its size, and why it can't go yet
    clean --project P --delete ID [ID...]         delete those. Asking for it says the work with them is finished
    clean --project P --forget ID                 take it off the list; the files stay

This is the only part of macshare that deletes, and it can't be undone, so a check that can't be made counts as failed.
There is no flag to skip one: what it refuses is Kaleb's to decide. It runs on the Mac only (it needs lsof there).
"""
import os
import re
import shutil
import stat
import subprocess
import time
import unicodedata

IDLE_MIN = 30          # nothing inside changed for this long
# Weights, datasets and secrets are never "can be rebuilt", whatever the listing says; files git has pushed are fine.
PRECIOUS = re.compile(r"\.(safetensors|gguf|ggml|ckpt|pth?|onnx|npz|parquet|arrow|jsonl|pem|key|p12)$|^pytorch_model"
                      r"|adapter|^\.env|^config\.local$|^id_(rsa|ed25519|ecdsa)", re.I)
PACKAGES = {"node_modules", "site-packages"}  # installed packages carry such names in their own test data
SHARED_TOP = {"mac-share", "vm-lease", "desktop", "documents", "downloads", "library", "movies", "music", "pictures",
              "public", "applications", "sites"}


class Refused(Exception):
    pass


def key(path):
    """The Mac's disk ignores case and accents' encoding, so paths are compared without them."""
    return unicodedata.normalize("NFC", path).casefold()


def covers(a, b):
    return key(b) == key(a) or key(b).startswith(key(a).rstrip("/") + "/")


def home():
    return os.path.realpath(os.path.expanduser("~"))


def in_place(path):
    """Whether a full path, in any spelling, is deep enough inside a place where projects work."""
    parts = key(path).strip("/").split("/")
    if covers(home(), path):
        rel = parts[len(key(home()).strip("/").split("/")):]
        top = rel[0] if rel else ""
        return (len(rel) >= 3 and rel[:2] == ["documents", "projects"]
                or len(rel) >= 3 and rel[:2] == ["library", "caches"]
                or len(rel) >= 2 and top == ".cache"
                or len(rel) >= 2 and top not in SHARED_TOP and not top.startswith("."))
    temp = re.match(r"/(private/)?tmp/([^/]+)|/private/var/folders/[^/]+/[^/]+/t/([^/]+)", key(path))
    name = temp and (temp.group(2) or temp.group(3))
    return bool(temp) and not (name.startswith("claude") and temp.end() == len(key(path)))


def place(path):
    """Refuse what is not there, not spelled as on disk, reached through a link, or not in a place for projects."""
    if not os.path.isabs(path) or os.path.normpath(path) != path:
        raise Refused("give the full path, with no `..`")
    if not os.path.lexists(path):
        raise Refused("it does not exist")
    real = os.path.realpath(path)
    if real != path:
        raise Refused("the path goes through a link; the real path is " + real)
    if ".git" in key(path).split("/"):
        raise Refused("it is inside a git folder")
    if not in_place(path):
        raise Refused("not a place projects may clean: only below ~/Documents/Projects, ~/.cache, ~/Library/Caches, "
                      "a project's own folder in the home folder, or a temporary folder")
    up = path
    while up != "/":  # the Mac's disk opens any spelling, but git matches the one on disk
        up, name = os.path.split(up)
        try:
            if name not in os.listdir(up):
                raise Refused("%s is spelled differently in %s" % (name, up))
        except PermissionError:
            raise Refused("can't look inside " + up)
    if os.path.ismount(path):
        raise Refused("it is a disk")


def identity(path):
    st = os.lstat(path)
    return [st.st_dev, st.st_ino, int(getattr(st, "st_birthtime", 0))]


def overlap(path, owned, own_id=None):
    for o in owned["live"]:
        if o["id"] != own_id and (covers(o["path"], path) or covers(path, o["path"])):
            raise Refused("it overlaps %s, listed by %s as %s" % (o["path"], o["project"], o["id"]))


def scan(path):
    """Walk the whole tree: (bytes on disk, newest change, git repositories, precious files)."""
    top = os.lstat(path)
    size, newest, repos, precious = 0, 0, [], []

    def look(p):
        nonlocal size, newest
        st = os.lstat(p)
        if st.st_dev != top.st_dev:
            raise Refused("another disk is mounted inside: " + p)
        if st.st_uid != os.getuid():
            raise Refused("another user owns " + p)
        size += st.st_blocks * 512
        newest = max(newest, st.st_mtime, st.st_ctime)  # ctime: an unpacked file keeps its old mtime
        name = os.path.basename(p)
        if not stat.S_ISDIR(st.st_mode) and PRECIOUS.search(name) and not PACKAGES & set(p.split("/")) \
                and "/.git/" not in p:
            precious.append(p)

    def unreadable(e):
        raise Refused("can't look inside %s" % e.filename)

    look(path)
    if stat.S_ISDIR(top.st_mode):
        for d, dirs, files in os.walk(path, onerror=unreadable):
            if ".git" in dirs or ".git" in files:
                repos.append(d)
            elif {"HEAD", "objects", "refs"} <= set(dirs + files) and os.path.basename(d) != ".git" and "/.git/" not in d:
                raise Refused("a bare git repository is inside: " + d)
            for n in dirs + files:
                look(os.path.join(d, n))
    return size, newest, repos, precious


def git(where, *args, feed=None, check=True):
    env = {k: v for k, v in os.environ.items() if not k.startswith("GIT_")}
    env.update(LC_ALL="C", GIT_OPTIONAL_LOCKS="0", GIT_TERMINAL_PROMPT="0", GIT_NO_LAZY_FETCH="1")
    try:
        r = subprocess.run(["git", "-C", where, "-c", "core.fsmonitor=false", *args], input=feed, env=env,
                           capture_output=True, text=True, timeout=120)
    except (OSError, subprocess.TimeoutExpired) as e:
        raise Refused("git could not check %s: %s" % (where, e))
    if check and r.returncode:
        raise Refused("git could not check %s: %s" % (where, r.stderr.strip()[-200:]))
    return r


def check_repo(root, path):
    """Everything in this checkout is committed, and on a server."""
    if git(root, "status", "--porcelain", "--untracked-files=all", "--ignore-submodules=none").stdout.strip():
        raise Refused("uncommitted or untracked files in " + root)
    for line in git(root, "ls-files", "-v", "-z").stdout.split("\0"):
        if line and (line[0].islower() or line[0] == "S") and os.path.lexists(os.path.join(root, line[2:])):
            raise Refused("git is told not to look at %s in %s, so changes in it don't show" % (line[2:], root))
    git_dir, common = (os.path.realpath(os.path.join(root, git(root, "rev-parse", what).stdout.strip()))
                       for what in ("--git-dir", "--git-common-dir"))
    if os.path.exists(os.path.join(git_dir, "locked")):
        raise Refused("a locked worktree: " + root)
    tips = ["HEAD"]
    if covers(path, common):  # the repository itself goes, with every branch, tag and stash in it
        tips += ["--branches", "--tags"]
        if git(root, "stash", "list").stdout.strip():
            raise Refused("stashed work in " + root)
        for line in git(root, "worktree", "list", "--porcelain").stdout.splitlines():
            if line.startswith("worktree ") and not covers(path, os.path.realpath(line[9:])):
                raise Refused("%s has a worktree outside it: %s" % (root, line[9:]))
    on_server = set()
    for line in git(root, "config", "--get-regexp", r"^remote\..*\.url$", check=False).stdout.splitlines():
        name, url = line.split(" ", 1)
        if re.match(r"(https|ssh)://|[\w.-]+@[\w.-]+:", url):  # a clone elsewhere on this Mac is no backup
            heads = git(root, "ls-remote", "--heads", "--tags", name[len("remote."):-len(".url")]).stdout
            on_server |= {h.split()[0] for h in heads.splitlines()}
    known = git(root, "cat-file", "--batch-check", feed="".join(s + "\n" for s in sorted(on_server))).stdout
    have = [k.split()[0] for k in known.splitlines() if not k.endswith("missing")]
    count = git(root, "rev-list", "--count", *tips, "--stdin", feed="".join("^%s\n" % s for s in have)).stdout.strip()
    if count != "0":
        raise Refused("%s commit(s) in %s are not on a server that answers now (if they were merged, `git fetch` first)"
                      % (count, root))


def check_git(path, repos, precious):
    around = git(os.path.dirname(path), "rev-parse", "--is-inside-git-dir", "--show-toplevel", check=False)
    if around.returncode == 0:  # a part of a checkout: only what git ignores may go
        inside, root = around.stdout.split("\n")[:2]
        if inside == "true":
            raise Refused("it is inside a git folder")
        if git(root, "ls-files", "--", path).stdout.strip():
            raise Refused("git tracks files in it")
        if path not in repos and git(root, "status", "--porcelain", "--untracked-files=all", "--", path).stdout.strip():
            raise Refused("git neither tracks nor ignores files in it, so they may be new work")
    elif "not a git repository" not in around.stderr:
        raise Refused("git could not check around it: " + around.stderr.strip()[-200:])
    for root in repos:
        check_repo(root, path)
    if precious:
        pushed = {os.path.join(r, f) for r in repos for f in git(r, "ls-files", "-z").stdout.split("\0") if f}
        left = [p for p in precious if p not in pushed]
        if left:
            raise Refused("%d file(s) that look like weights, data or secrets, such as %s: ask Kaleb" % (len(left), left[0]))


def check_unused(path):
    """No process of this user has a file in it open, works in it, runs from it, or names it on its command line."""
    lsof = shutil.which("lsof", path=os.environ.get("PATH", "") + ":/usr/sbin:/usr/bin")
    if not lsof:
        raise Refused("lsof is missing, so open files can't be checked")
    env = dict(os.environ, LC_ALL="C")
    lines = subprocess.run([lsof, "-nPw", "-u", str(os.getuid()), "-Fpcn"], capture_output=True, timeout=120,
                           env=env).stdout.decode("utf-8", "replace").splitlines()
    pid, command, seen_self = 0, "", False
    for line in lines:
        if line[:1] == "p":
            pid = int(line[1:])
            seen_self |= pid == os.getpid()
        elif line[:1] == "c":
            command = line[1:]
        elif line[:1] == "n" and pid != os.getpid() and covers(path, line[1:]):
            raise Refused("in use by pid %d (%s): %s" % (pid, command, line[1:]))
    if not seen_self:
        raise Refused("lsof gave no usable answer, so open files can't be checked")
    procs = {}
    for line in subprocess.run(["ps", "-axo", "pid=,ppid=,command="], capture_output=True, timeout=30,
                               env=env).stdout.decode("utf-8", "replace").splitlines():
        p = line.split(None, 2)
        if len(p) == 3:
            procs[int(p[0])] = (int(p[1]), p[2])
    if os.getpid() not in procs:
        raise Refused("ps gave no usable answer, so running programs can't be checked")
    ours, up = set(), os.getpid()
    while up in procs and up not in ours:  # this command and the shells that started it may name the path
        ours.add(up)
        up = procs[up][0]
    for pid, (_, command) in procs.items():
        if pid not in ours and re.search(re.escape(key(path)) + r"(?![^/\s'\":;,)])", key(command)):
            raise Refused("pid %d names it on its command line: %s" % (pid, command[:120]))


def waiting_name(o):
    return os.path.join(os.path.dirname(o["path"]), ".macshare-deleting-" + o["id"])


def check(o, owned):
    """Every condition for deleting o; returns its size, raises Refused."""
    place(o["path"])
    if identity(o["path"]) != o["identity"]:
        raise Refused("it was replaced since it was listed; forget it and list it again if it is yours")
    overlap(o["path"], owned, o["id"])
    size, newest, repos, precious = scan(o["path"])
    idle = (float(os.environ.get("MACSHARE_CLEAN_NOW") or time.time()) - newest) / 60  # the variable: tests
    if idle < IDLE_MIN:
        raise Refused("something in it changed %d minutes ago (it must rest %d)" % (max(idle, 0), IDLE_MIN))
    check_git(o["path"], repos, precious)
    check_unused(o["path"])
    return size


def delete(o, owned):
    """Check, move aside in one step, check again that nothing got hold of it, then delete. Returns the bytes freed."""
    aside = waiting_name(o)
    if os.path.lexists(aside) and not os.path.lexists(o["path"]):  # an earlier delete passed its checks and was cut short
        if identity(aside) != o["identity"]:
            raise Refused("%s is not what was moved there" % aside)
        size = scan(aside)[0]
    else:
        size = check(o, owned)
        if os.path.lexists(aside):
            raise Refused("%s is in the way" % aside)
        os.rename(o["path"], aside)
        try:
            check_unused(aside)
            check_unused(o["path"])
        except BaseException:
            os.rename(aside, o["path"])
            raise
    if os.path.isdir(aside):
        shutil.rmtree(aside)  # it removes links, never what they point to
    else:
        os.remove(aside)
    return size


def mb(size):
    return "%.1f GB" % (size / 2**30) if size >= 2**30 else "%d MB" % (size >> 20)
