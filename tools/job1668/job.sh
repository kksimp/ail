#!/bin/bash
# ADR 1668 check, from a kksimp/ail checkout on Linux: bash job.sh SHA [full]
# Changes nothing outside the checkout and a temp folder; pushes nothing.
sha=$1; mode=${2:-quick}; main=e2f012db6fb72efb8f328c5539a8079931e384f7
git fetch -q origin claude/project-thread-iu0ey9 || exit 1
[ -z "$(git status --porcelain -uno)" ] || { echo "checkout has uncommitted changes"; exit 1; }
git checkout -q --detach "$sha" || exit 1
echo "HEAD $(git rev-parse HEAD) on $(uname -srm), $(nproc) cores"
export AIL_FIX=0 AIL_CHECK_TESTS=0
o=$(mktemp -d)
cat > "$o/bench.ail" <<'EOP'
struct Bank
    bands List[List[float]]
    out List[float]

fn Bank.mix(mut self) float
    mut t := 0.0
    for i in 0..self.bands.len()
        for j in 0..self.bands[i].len()
            self.out[j] += self.bands[i][j]
            t += self.bands[i][j]
    t

fn Bank.mix_rows(mut self) float
    mut t := 0.0
    for row in self.bands
        for j in 0..row.len()
            self.out[j] += row[j]
            t += row[j]
    t

fn part_a(p List[float], m List[float]) List[float]
    mut xs := [0.0 for _ in 0..p.len()]
    for t in 0..p.len() / 512
        b := t * 512
        for ch in 0..512
            xs[b + ch] = (p[b + ch] - m[ch]) * m[ch]
    xs

fn mk(r int) List[float]
    [((i * 7 + r) % 1000).to_float() * 0.001 for i in 0..256 * 512]

fn work(i int) List[u8]
    mut out := List[u8]()
    mut s := 0
    for k in 0..2000000
        s = (s * 31 + k * i) % 1000003
        if k % 1000 == 0
            out.push_u8(s % 256)
    out

fn sq(a int) List[float]
    mut s := 0.0
    for i in 0..3000000
        s += (i + a).to_float().sqrt()
    [s]

fn main()
    parts := [mk(r) par for r in 0..75]
    m := [0.5 for _ in 0..512]
    mut t := time.mono_ns()
    a := [part_a(p, m) par for p in parts]
    print("2852 by element {(time.mono_ns() - t) / 1000} us")
    t = time.mono_ns()
    b := [part_a(parts[i], m) par for i in 0..parts.len()]
    print("2852 indexed    {(time.mono_ns() - t) / 1000} us, same {a == b}")
    t = time.mono_ns()
    xs := [work(i) par for i in [j for j in 0..64]]
    print("2775 comprehension {(time.mono_ns() - t) / 1000} us")
    t = time.mono_ns()
    mut ys := List[List[u8]]()
    par for i in 0..64
        ys.push(work(i))
    print("2775 statement     {(time.mono_ns() - t) / 1000} us, same {xs == ys}")
    mut y := [0.0 for _ in 0..8]
    t = time.mono_ns()
    par for k in 0..8
        mut zs := List[float]()
        if k >= 0
            zs = sq(k)
        y[k] = zs[0]
    print("2728 List[T]() {(time.mono_ns() - t) / 1000} us")
    mut bank := Bank(
        bands: [[(j % 7).to_float() for j in 0..2000] for _ in 0..2000],
        out: [0.0 for _ in 0..2000],
    )
    for _ in 0..3
        t = time.mono_ns()
        p := bank.mix()
        u := time.mono_ns()
        q := bank.mix_rows()
        print("2859 indexed {(u - t) / 1000} us, rows {(time.mono_ns() - u) / 1000} us, same {p == q}")
EOP
cat > "$o/paint.ail" <<'EOP'
use std.image

fn main() ! font.FontError
    f := font.parse(fs.read_bytes("tests/fonts/lora-ascii.ttf") else b"")?
    m := f.mask("Title text", 90.0)
    img := image.solid(1080, 1920, 0x204060ff) else return
    mut t := time.mono_ns()
    mut out := img
    for k in 0..20
        out = font.paint(out, m, 100, 200 + k, 0xffffff80)
    print("2867 paint x20 {(time.mono_ns() - t) / 1000} us {out.pixel(300, 190)}")
EOP
cp "$o/paint.ail" "$o/into.ail"
cat >> "$o/into.ail" <<'EOP'
    t = time.mono_ns()
    mut px := img.pixels.to_list()
    for k in 0..20
        font.paint_into(mut px, 1080, m, 100, 200 + k, 0xffffff80)
    done := image.Image(width: 1080, height: 1920, pixels: bytes.from_list(px))
    print("2867 paint_into x20 {(time.mono_ns() - t) / 1000} us {done.pixel(300, 190)} same {done.pixels == out.pixels}")
EOP
run() { # name file: build, run with the pool log, print both
  ./ail build "$2" -o "$o/$1" >"$o/$1.log" 2>&1 || { echo "BUILD FAILED $1"; tail -40 "$o/$1.log"; return; }
  grep -i warning "$o/$1.log" | head -10
  for k in 1 2; do "$o/$1" 2>&1 | head -40; done
  echo "regions: $(AIL_PAR_LOG=1 "$o/$1" 2>&1 | grep -c '^par: .*workers')"
}
echo "== main $main"
git checkout -q $main -- compiler std && rm -f compiler/mir/lower_apart.ail compiler/mir/lower_pariter.ail
run bench0 "$o/bench.ail"; run paint0 "$o/paint.ail"; run own0 tests/native/run/for_row_in_place.ail
git checkout -q HEAD -- compiler std; git status --short -uno | head
echo "== the branch"
/usr/bin/time -f "check compiler %es %MKB" ./ail check --no-tests compiler/main.ail 2>&1 | grep -v ": warning\[" | tail -60
./ail fmt --check $(git diff --name-only --diff-filter=AM $main HEAD -- '*.ail') 2>&1 | head -200
run bench1 "$o/bench.ail"; run paint1 "$o/paint.ail"; run into1 "$o/into.ail"
echo "== tests"
for t in for_row_in_place par_list_forms for_field_copy for_copy_paths for_copy_colls for_field_in_place for_field_recursive for_snap_exprs own_comp_tuple_move par_basic par_build par_build_trap par_learn par_mut_elem par_nested par_nested_call par_ref_call par_scan_more par_self par_split par_split_trap par_sums par_trap; do
  ./ail build tests/native/run/$t.ail -o "$o/$t" >"$o/$t.log" 2>&1 || { echo "BUILD FAILED $t"; tail -40 "$o/$t.log"; continue; }
  want=0; [ -f tests/native/golden/$t.status ] && want=$(cat tests/native/golden/$t.status)
  for n in 1 4 ""; do
    AIL_THREADS=$n; [ -n "$n" ] && export AIL_THREADS || unset AIL_THREADS
    "$o/$t" >"$o/$t.out" 2>"$o/$t.err"; rc=$?
    cmp -s tests/native/golden/$t.out "$o/$t.out" && [ $rc = "$want" ] || { echo "RED $t threads=${n:-all} exit $rc want $want"; diff tests/native/golden/$t.out "$o/$t.out" | head -20; head -5 "$o/$t.err"; }
  done
  unset AIL_THREADS
done
grep -h "conc.par.13" "$o"/par_list_forms.log | head
echo "regions in par_list_forms: $(AIL_PAR_LOG=1 "$o/par_list_forms" 2>&1 | grep -c '^par: .*workers')"
./ail check tests/native/run/par_list_forms.ail 2>&1 | tail -15
run raster tests/cases/std_font_raster.ail >"$o/raster.txt"; diff <("$o/raster") tests/cases/std_font_raster.out && echo "raster SAME AS GOLDEN"
/usr/bin/time -f "build compiler %es %MKB" ./ail build compiler/main.ail -o "$o/cc" 2>&1 | tail -5
[ "$mode" = full ] || exit 0
tools/gate/mac-gate.sh nativex@0/4 nativex@1/4 nativex@2/4 nativex@3/4 cases@0/4 cases@1/4 cases@2/4 cases@3/4 spec@0/4 spec@1/4 spec@2/4 spec@3/4 examples std native_misc diff mistakes checkbench corpus@0/4 corpus@1/4 corpus@2/4 corpus@3/4 stress fmt golden api_card docs selfhost1 2>&1 | tail -200
