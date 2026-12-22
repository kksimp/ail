#!/usr/bin/env python3
"""Tests for macshare clean: a throwaway home folder, real git repositories, real processes. Run: tools/macshare/run.sh test"""
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
import unittest

import cleanup

TOOL = os.path.join(os.path.dirname(os.path.abspath(__file__)), "macshare.py")


class Case(unittest.TestCase):
    def setUp(self):
        self.home = os.path.realpath(tempfile.mkdtemp(prefix="macshare-home-"))
        self.kids = []
        self.age = 7200  # how long ago everything was made, as clean sees it
        self.projects = self.home + "/Documents/Projects"
        self.server = self.home + "/server"  # stands in for https://git.test/
        os.makedirs(self.projects)
        os.makedirs(self.server)
        with open(self.home + "/.gitconfig", "w") as f:
            f.write('[url "%s/"]\n\tinsteadOf = https://git.test/\n[user]\n\tname = t\n\temail = t@t\n'
                    '[init]\n\tdefaultBranch = main\n[protocol "file"]\n\tallow = always\n' % self.server)

    def tearDown(self):
        for k in self.kids:
            k.kill()
            k.wait()
        shutil.rmtree(self.home)

    def env(self):
        e = {k: v for k, v in os.environ.items() if not k.startswith(("MACSHARE", "GIT_"))}
        return dict(e, HOME=self.home, MACSHARE_DIR=self.home + "/mac-share", GIT_CONFIG_NOSYSTEM="1",
                    MACSHARE_CLEAN_NOW=str(time.time() + self.age))

    def clean(self, project, *a, rc=0):
        r = subprocess.run([sys.executable, TOOL, "clean", "--project", project, *a], env=self.env(), cwd="/",
                           capture_output=True, text=True, timeout=60)
        self.assertEqual(r.returncode, rc, (a, r.stdout, r.stderr))
        return (r.stdout + r.stderr).strip()

    def own(self, path, project="ail", rc=0):
        return self.clean(project, "--own", path, "--rebuild", "run the build again", rc=rc)

    def git(self, where, *a):
        return subprocess.run(["git", "-C", where, *a], env=self.env(), check=True, capture_output=True, text=True).stdout

    def folder(self, path, *files):
        os.makedirs(path, exist_ok=True)
        for f in files or ("out.o",):
            os.makedirs(os.path.dirname(os.path.join(path, f)), exist_ok=True)
            with open(os.path.join(path, f), "w") as h:
                h.write("x" * 5000)
        return path

    def repo(self, name="app"):
        """A checkout whose one commit is on the server."""
        self.git(self.server, "init", "-q", "--bare", name)
        path = self.folder(self.projects + "/" + name, "a.txt")
        self.git(path, "init", "-q")
        with open(path + "/.gitignore", "w") as f:
            f.write("build/\n")
        self.git(path, "add", ".")
        self.git(path, "commit", "-qm", "one")
        self.git(path, "remote", "add", "origin", "https://git.test/" + name)
        self.git(path, "push", "-q", "origin", "main")
        return path

    def kept(self, path, why, project="ail"):
        """Listed, the dry run and the delete both refuse for this reason, and every file is still there."""
        oid = self.own(path, project)
        before = sorted(os.path.join(d, n) for d, ds, fs in os.walk(path) for n in ds + fs)
        line = [x for x in self.clean(project).splitlines() if x.startswith(oid)]
        self.assertIn(why, line[0])
        self.assertIn(why, self.clean(project, "--delete", oid, rc=3))
        self.assertEqual(before, sorted(os.path.join(d, n) for d, ds, fs in os.walk(path) for n in ds + fs))
        self.assertTrue(os.path.exists(path))
        return oid

    def goes(self, path, project="ail"):
        oid = self.own(path, project)
        self.assertIn("can be deleted", self.clean(project))
        self.assertTrue(os.path.exists(path))
        self.assertIn(" deleted", self.clean(project, "--delete", oid))
        self.assertFalse(os.path.exists(path))
        self.assertEqual([n for n in os.listdir(os.path.dirname(path)) if n.startswith(".macshare")], [])

    def test_a_finished_folder_goes_and_is_logged(self):
        path = self.folder(self.home + "/ail-final/logs")
        keep = self.folder(self.home + "/ail-final/keep")
        self.goes(path)
        self.assertTrue(os.path.exists(keep))
        with open(self.home + "/mac-share/log.txt") as f:
            self.assertRegex(f.read(), r"DELETED \w+ \[ail\] %s, .*run the build again" % re.escape(path))
        with open(self.home + "/mac-share/owned.json") as f:
            owned = json.load(f)
        self.assertEqual((owned["live"], owned["gone"][0]["path"], owned["gone"][0]["size"] > 0), ([], path, True))

    def test_a_single_file_goes(self):
        self.folder(self.home + "/ail-final", "big.log", "other.log")
        self.goes(self.home + "/ail-final/big.log")
        self.assertTrue(os.path.exists(self.home + "/ail-final/other.log"))

    def test_shared_and_personal_places_are_refused(self):
        for p in ("", "/Documents", "/Documents/Projects", "/Documents/Taxes/2026", "/Library", "/Library/Caches",
                  "/Library/Keychains/x", "/.ssh/x", "/.claude/projects/x", "/Pictures/a/b", "/Downloads/a", "/top",
                  "/mac-share/files", "/vm-lease/x", "/.cache", "/documents/taxes/2026"):
            os.makedirs(self.home + p, exist_ok=True)
            self.assertIn("not a place", self.own(self.home + p, rc=3), p)
        for p in ("/", "/usr", "/etc", "/tmp", "/Volumes"):
            if os.path.exists(p) and os.path.realpath(p) == p:
                self.assertIn("not a place", self.own(p, rc=3), p)

    def test_places_and_overlaps_ignore_spelling(self):
        # The path checks alone, with no disk: on the Mac /DOCUMENTS/Taxes opens /Documents/Taxes.
        home = cleanup.home()
        for p in ("/DOCUMENTS/Taxes/2026", "/documents/projects", "/library/Keychains/x", "/LIBRARY/caches", "/.SSH/x",
                  "/pictures/A/b", "/MAC-share/files", "/.Claude/x/y", ""):
            self.assertFalse(cleanup.in_place(home + p), p)
        for p in ("/DOCUMENTS/projects/app", "/library/CACHES/x", "/.Cache/x", "/Work/a"):
            self.assertTrue(cleanup.in_place(home + p), p)
        self.assertFalse(cleanup.in_place(home.upper() + "/documents/taxes/2026"))
        for p in ("/tmp", "/private/tmp", "/tmp/claude-501", "/private/tmp/Claude-501", "/PRIVATE/tmp/claude-501",
                  "/private/var/folders/ab/cd", "/private/var/folders/ab/cd/T", "/private/var/folders/ab/cd/C/x",
                  "/Volumes/mac.apk/x/y", "/Users", "/System/Volumes/Data" + home + "/Work/a", "/"):
            self.assertFalse(cleanup.in_place(p), p)
        for p in ("/tmp/x", "/private/tmp/x", "/private/tmp/claude-501/x", "/private/var/folders/ab/cd/T/x"):
            self.assertTrue(cleanup.in_place(p), p)
        owned = {"live": [{"id": "1", "project": "allium", "path": "/w/Caf\u00e9/b"}]}
        for p in ("/w/Caf\u00e9/b", "/W/CAFE\u0301/B", "/w/cafe\u0301", "/W", "/w/CAF\u00c9/b/deep"):
            with self.assertRaisesRegex(cleanup.Refused, "overlaps"):
                cleanup.overlap(p, owned)
        for p in ("/w/caf\u00e9/bb", "/w/caf\u00e9/c", "/w2"):
            cleanup.overlap(p, owned)

    def test_another_spelling_or_name_of_a_real_path_is_refused(self):
        path = self.folder(self.home + "/Work/Build")
        other = self.home + "/wORK/bUILD"
        self.assertIn("spelled differently" if os.path.exists(other) else "does not exist", self.own(other, rc=3))
        with tempfile.TemporaryDirectory(dir="/tmp", prefix="macshare-t-") as t:
            through_link = os.path.realpath("/tmp") != "/tmp"  # the Mac: /tmp is a link to /private/tmp
            said = self.own(t, rc=3 if through_link else 0)
            if through_link:
                self.assertIn("goes through a link", said)
                self.own(os.path.realpath(t))
        self.own(path)

    def test_links_and_dotdot_do_not_lead_elsewhere(self):
        target = self.folder(self.home + "/Pictures/mine")
        self.folder(self.home + "/ail-final/a")
        os.symlink(target, self.home + "/ail-final/link")
        self.assertIn("goes through a link", self.own(self.home + "/ail-final/link", rc=3))
        self.assertIn("goes through a link", self.own(self.home + "/ail-final/link/out.o", rc=3))
        self.assertIn("not a place", self.own(self.home + "/ail-final/../Pictures/mine", rc=3))
        os.symlink(target, self.home + "/ail-final/a/inner")
        self.goes(self.home + "/ail-final/a")  # the link inside goes, what it points to stays
        self.assertTrue(os.path.exists(target + "/out.o"))

    def test_a_folder_swapped_for_a_link_or_another_folder_is_kept(self):
        target = self.folder(self.home + "/Pictures/mine")
        path = self.folder(self.home + "/ail-final/a")
        oid = self.own(path)
        os.rename(path, path + "-old")
        os.symlink(target, path)
        self.assertIn("goes through a link", self.clean("ail", "--delete", oid, rc=3))
        os.remove(path)
        self.folder(path)
        self.assertIn("replaced since", self.clean("ail", "--delete", oid, rc=3))
        self.assertTrue(os.path.exists(path) and os.path.exists(target + "/out.o"))

    def test_projects_cannot_touch_each_others_files(self):
        path = self.folder(self.home + "/work/a")
        self.folder(path + "/b")
        oid = self.own(path + "/b", "allium")
        for p in (path, path + "/b", path + "/b/out.o"):
            self.assertIn("overlaps", self.own(p, "ail", rc=3))
        self.assertIn("not on ail's list", self.clean("ail", "--delete", oid, rc=3))
        self.assertIn("not on ail's list", self.clean("ail", "--forget", oid, rc=3))
        self.clean("allium", "--forget", oid)
        self.own(path, "ail")
        self.assertTrue(os.path.exists(path + "/b/out.o"))

    def test_an_overlap_written_past_the_command_line_is_refused(self):
        path = self.folder(self.home + "/work/a")
        self.own(path, "allium")
        with open(self.home + "/mac-share/inbox/1-own.json", "w") as f:
            json.dump({"op": "own", "id": "ffffffff", "project": "ail", "path": path, "rebuild": "x" * 10, "identity": []}, f)
        self.assertIn("ail has listed nothing", self.clean("ail"))

    def test_files_in_use_are_kept(self):
        path = self.folder(self.home + "/work/open")
        self.kids.append(subprocess.Popen(["tail", "-f", path + "/out.o"], stdout=subprocess.DEVNULL, cwd="/"))
        self.kept(path, "in use by pid")
        path = self.folder(self.home + "/work/cwd")
        self.kids.append(subprocess.Popen(["sleep", "60"], cwd=path))
        self.kept(path, "in use by pid")
        path = self.folder(self.home + "/work/named")
        self.kids.append(subprocess.Popen([sys.executable, "-c", "import time; time.sleep(60)", path + "/out.o"], cwd="/"))
        self.kept(path, "names it on its command line")
        self.goes(self.folder(self.home + "/work/name"))  # only a longer name is in use

    def test_recent_changes_are_kept(self):
        path = self.folder(self.home + "/work/new/deep")
        os.utime(path + "/out.o", (1, 1))  # an old date on a new file does not help
        self.age = 25 * 60
        self.kept(self.home + "/work/new", "changed 25 minutes ago")

    def test_weights_data_and_secrets_are_kept(self):
        for i, name in enumerate(("m.safetensors", "sub/m.GGUF", "train.jsonl", ".env", "config.local", "adapters.bin")):
            self.kept(self.folder(self.home + "/work/w%d" % i, name), "ask Kaleb")
        self.goes(self.folder(self.home + "/work/venv", "lib/site-packages/certifi/cacert.pem"))

    def test_a_pushed_checkout_goes(self):
        self.goes(self.repo())

    def test_unfinished_git_work_is_kept(self):
        def untracked(p): self.folder(p, "new.txt")
        def edited(p):
            with open(p + "/a.txt", "a") as f:
                f.write("more")
        def stash(p): edited(p); self.git(p, "stash")
        def commit(p): self.git(p, "commit", "-qm", "two", "--allow-empty")
        def branch(p): self.git(p, "checkout", "-qb", "side"); commit(p); self.git(p, "checkout", "-q", "main")
        def detached(p): self.git(p, "checkout", "-q", "--detach"); commit(p)
        def tag(p): branch(p); self.git(p, "tag", "t", "side"); self.git(p, "branch", "-qD", "side")
        def gone_from_server(p): shutil.rmtree(self.server + "/" + os.path.basename(p))
        def local_only(p): self.git(p, "remote", "set-url", "origin", self.server + "/" + os.path.basename(p))
        def hidden(p): self.git(p, "update-index", "--assume-unchanged", "a.txt"); edited(p)
        def worktree(p): self.git(p, "worktree", "add", "-q", self.home + "/work/wt")
        os.makedirs(self.home + "/work")
        for change, why in ((untracked, "uncommitted or untracked"), (edited, "uncommitted or untracked"),
                            (stash, "stashed work"), (commit, "1 commit(s)"), (branch, "1 commit(s)"),
                            (detached, "1 commit(s)"), (tag, "1 commit(s)"), (gone_from_server, "git could not check"),
                            (local_only, "1 commit(s)"), (hidden, "told not to look"), (worktree, "has a worktree outside")):
            with self.subTest(change.__name__):
                p = self.repo(change.__name__)
                change(p)
                self.kept(p, why)

    def test_a_checkout_deep_inside_is_checked_too(self):
        p = self.repo()
        outer = self.home + "/work/outer"
        os.makedirs(outer)
        shutil.move(p, outer + "/deep")
        self.git(outer + "/deep", "commit", "-qm", "two", "--allow-empty")
        self.kept(outer, "1 commit(s)")

    def test_a_linked_worktree_goes_only_when_pushed(self):
        p = self.repo()
        os.makedirs(self.home + "/work")
        self.git(p, "worktree", "add", "-q", self.home + "/work/a")
        self.git(p, "worktree", "add", "-q", self.home + "/work/b")
        self.git(self.home + "/work/b", "commit", "-qm", "two", "--allow-empty")
        self.git(p, "stash", "list")
        self.goes(self.home + "/work/a")
        self.kept(self.home + "/work/b", "1 commit(s)")
        self.git(p, "status")  # the main checkout still works

    def test_inside_a_checkout_only_ignored_files_go(self):
        p = self.repo()
        self.assertIn("git tracks files", self.clean("ail", "--delete", self.own(p + "/a.txt"), rc=3))
        self.kept(self.folder(p + "/src2", "new.ail"), "may be new work")
        self.assertIn("inside a git folder", self.own(p + "/.git/objects", rc=3))
        self.goes(self.folder(p + "/build"))
        self.git(p, "status")

    def test_a_bare_repository_is_kept(self):
        self.repo()
        os.makedirs(self.home + "/work")
        shutil.move(self.server + "/app", self.home + "/work/app")
        self.kept(self.home + "/work/app", "bare git repository")

    def test_a_cut_short_delete_is_finished_by_the_next(self):
        path = self.folder(self.home + "/work/a", "x", "y")
        oid = self.own(path)
        os.rename(path, self.home + "/work/.macshare-deleting-" + oid)
        self.assertIn(" deleted", self.clean("ail", "--delete", oid))
        self.assertEqual(os.listdir(self.home + "/work"), [])

    def test_listing_needs_a_way_back(self):
        path = self.folder(self.home + "/work/a")
        self.assertIn("how to get it back", self.clean("ail", "--own", path, rc=2))


if __name__ == "__main__":
    unittest.main()
