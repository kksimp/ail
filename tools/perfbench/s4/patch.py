"""Writes WORK/lzr_pN: WORK/lzr with find's inner match loop rewritten to base+index addressing."""
import os
import shutil
import subprocess
import sys

work = sys.argv[1]
binary = open(os.path.join(work, "lzr"), "rb").read()

# xor ebx,ebx; cmp rbx,r12; jge rel32 ...
HEAD = bytes.fromhex("31db" "493bdc" "0f8d")
# ... lea rdx,[rcx+rbx]; lea r15,[rsi+rbx]; mov r15,[rdi+r15*8]; mov rdx,[rdi+rdx*8];
# cmp r15,rdx; jne rel32; add rbx,1; cmp rbx,r12; jl head
BODY = bytes.fromhex("488d1419" "4c8d3c1e" "4e8b3cff" "488b14d7" "4c3bfa" "0f85")
TAIL = bytes.fromhex("4883c301" "493bdc" "7cde" "e9")

hits = []
at = binary.find(HEAD)
while at >= 0:
    if binary[at + 11:at + 11 + len(BODY)] == BODY and binary[at + 36:at + 36 + len(TAIL)] == TAIL:
        hits.append(at)
    at = binary.find(HEAD, at + 1)
if len(hits) != 1:
    sys.exit(f"find's loop not as expected ({len(hits)} matches): the compiler's output changed")
start = hits[0]
addr = 0x400000 + start
exit_addr = addr + 11 + int.from_bytes(binary[start + 7:start + 11], "little", signed=True)
# The region we may overwrite: the loop plus its trailing jmp and padding.
limit = 64

for pad in (0, 4, 8, 12):
    source = os.path.join(work, "p.s")
    with open(source, "w") as f:
        f.write(f""".intel_syntax noprefix
.globl _start
_start:
 xor ebx,ebx
 lea rdx,[rdi+rcx*8]
 lea r15,[rdi+rsi*8]
 cmp rbx,r12
 jge out
 .nops {pad}
1:
 mov rax,[r15+rbx*8]
 cmp rax,[rdx+rbx*8]
 jne out
 add rbx,1
 cmp rbx,r12
 jl 1b
 jmp out
""")
    obj, elf, raw = (os.path.join(work, n) for n in ("p.o", "p.elf", "p.bin"))
    subprocess.run(["as", source, "-o", obj], check=True)
    subprocess.run(["ld", f"-Ttext={addr:#x}", f"--defsym=out={exit_addr:#x}", obj, "-o", elf], check=True)
    subprocess.run(["objcopy", "-O", "binary", "-j", ".text", elf, raw], check=True)
    code = open(raw, "rb").read()
    if len(code) > limit:
        sys.exit(f"patch is {len(code)} bytes, over {limit}")
    out = os.path.join(work, f"lzr_p{pad}")
    shutil.copy(os.path.join(work, "lzr"), out)
    with open(out, "r+b") as f:
        f.seek(start)
        f.write(code)
    print(f"lzr_p{pad}: loop at {addr:#x}, {len(code)} bytes")
