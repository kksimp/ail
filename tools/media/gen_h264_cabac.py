"""Prints the CABAC tables at the end of std/video/h264.ail (ADR 1624) from an OpenH264 checkout
(BSD-2-Clause): python3 tools/media/gen_h264_cabac.py OPENH264_DIR > tables.txt
Then run `./ail fmt std/video/h264.ail`, which lays the numbers out (fmt.fill)."""
import re, sys
src=open(sys.argv[1]+'/codec/common/src/common_tables.cpp').read()
def block(name):
    i=src.index(name); j=src.index('{',i); depth=0
    for k in range(j,len(src)):
        if src[k]=='{':depth+=1
        elif src[k]=='}':
            depth-=1
            if depth==0: return src[j:k+1]
def nums(s): return [int(x) for x in re.findall(r'-?\d+',re.sub(r'//[^\n]*|/\*.*?\*/','',s,flags=re.S))]
i0=src.index('g_kiCabacGlobalContextIdx[WELS_CONTEXT_COUNT][4][2] =');seg=src[i0:src.index('};',i0)]
seg=seg.replace('CTX_NA','0')
ctx=[int(x) for e in re.findall(r'\{\{[^}]*\},\s*\{[^}]*\},\s*\{[^}]*\},\s*\{[^}]*\}\}',seg) for x in re.findall(r'-?\d+',e)]
assert len(ctx)==460*8,len(ctx)
lps=nums(block('g_kuiCabacRangeLps[64][4] ='))
st=nums(block('g_kuiStateTransTable[64][2] ='))
def fmt(name,xs,per=16):
    lines=[", ".join(str(x) for x in xs[i:i+per]) for i in range(0,len(xs),per)]
    return f"{name} := [\n" + ",\n".join("    "+l for l in lines) + ",\n]\n"
out=["## CABAC tables of Rec. ITU-T H.264 (02/2016): Tables 9-12 to 9-33 (m, n of each context,",
"## for I slices and cabac_init_idc 0 to 2), 9-44 (rangeTabLPS) and 9-45 (state transitions).",
"",
"## CTX_MN[(ctx * 4 + model) * 2 + k]: model 0 is I slices, 1 + cabac_init_idc for P; k 0 is m, 1 is n.",
fmt("CTX_MN",ctx,16),
"## RANGE_LPS[state * 4 + qCodIRangeIdx] (Table 9-44).",
fmt("RANGE_LPS",lps,16),
"## NEXT_LPS[state], NEXT_MPS[state] (Table 9-45).",
fmt("NEXT_LPS",st[0::2]),
fmt("NEXT_MPS",st[1::2])]
sys.stdout.write("\n".join(out))
