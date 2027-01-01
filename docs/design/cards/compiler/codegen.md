# compiler: codegen

## codegen
```
pub codegen.FLOAT_BASE := 32  ## Where a value lives: a register (0-63, targets number vector registers
pub codegen.SLOT_BASE := 1000
pub codegen.REMAT := -2
pub codegen.NOWHERE := -1
pub struct codegen.Target  ## The registers a target lets the allocator use, best first.
pub struct codegen.Alloc
pub struct codegen.Hole  ## A value kept in a stack slot across a loop that never touches it, so the
pub fn codegen.is_remat(mir.Inst) bool  ## Whether an instruction's value is rebuilt at each use instead of held.
pub fn codegen.is_call(mir.Inst) bool  ## Whether an instruction clobbers the caller-saved registers.
pub fn codegen.is_push(mir.Inst) bool
pub fn codegen.is_poll(mir.Inst) bool  ## A loop's stop point for the collector (mir/gcpoll.ail, mem.gc.2): a look
pub fn codegen.caller_used(codegen.Alloc, codegen.Target) List[int]  ## The caller-saved registers that hold some value of the function.
pub fn codegen.allocate(mir.Func, codegen.Target) codegen.Alloc
pub struct codegen.Reloc  ## A field of the code to patch once addresses are known: `kind` is "rel32"
pub struct codegen.CallRow  ## A user call: its return address (an offset in `code`), the position of
pub struct codegen.Image
pub fn codegen.new_image() codegen.Image
pub fn codegen.add_str(mut codegen.Image, str, str) [mutates]  ## A string object (native-abi.md §2) in the read-only data, once per symbol.
pub fn codegen.f64_sym(float) str  ## The symbol of a float constant in the read-only data (`add_f64`).
pub fn codegen.add_v32(mut codegen.Image, int) str [mutates]  ## A vector constant in the read-only data: the 64 bits `bits` four times (32 bytes, aligned to 32), which a `Vec4` or a
pub struct codegen.Sites  ## The module's sites, shared by reference: a code generator keeps one per
pub fn codegen.add_sites(ref codegen.Sites, mir.Module) [mutates]  ## The sites the late passes (mir/late.ail) added to `m` since the last function.
pub fn codegen.add_f64(mut codegen.Image, float) str [mutates]  ## A float constant in the read-only data; gives its symbol.
pub fn codegen.linux_import(str) bool  ## Whether `sym` (a `libsys.` name without its prefix) is a libc function a
pub fn codegen.import_slot(mut codegen.Image, str) int [mutates]  ## The slot of import `sym`, added on first use.
pub fn codegen.align(mut List[u8], int) [mutates]
pub fn codegen.push64(mut List[u8], int) [mutates]
pub fn codegen.utf8(str) List[u8]  ## The UTF-8 bytes of a string.
pub fn codegen.emitted(mir.Func) mir.Func  ## `f` once its code is in the image: the name and the parameters, which the trap texts and the call table read.
pub fn codegen.add_trap_texts(mut codegen.Image, mir.Module, Map[str, bool], int, str) [mutates]  ## The constant texts a trap stub passes to `rt.trap` (native-abi.md §7):
pub fn codegen.add_call_table(mut codegen.Image, mir.Module) [mutates]  ## Append the call table the runtime reads to print a trap's stack
pub fn codegen.takes_params(mir.Module) Map[str, bool]  ## Whether each function of `m` takes parameters, by name: made once, as one walk of the functions for each trap
pub codegen.IQ2_GRID_XXS := ...
pub codegen.IQ2_GRID_XS := ...
pub codegen.IQ2_GRID_S := ...
pub codegen.IQ2_TAB_XXS := 0
pub codegen.IQ2_TAB_XS := 2048
pub codegen.IQ2_TAB_S := 6144
pub codegen.IQ2_TAB_SIGN := 14336
pub codegen.IQ2_TAB_KSIGN := 16384
pub codegen.IQ2_TAB_SCALE := 17408
pub codegen.IQ2_TAB_SBYTE := 25600
pub codegen.IQ2_TAB_SBIT := 25632
pub codegen.IQ2_TAB_ONE := 25664
pub codegen.IQ2_TAB_HSHUF := 25696
pub codegen.IQ2_TAB_HMUL := 25760
pub codegen.IQ2_TAB_HMASK := 25792
pub codegen.IQ2_TAB_BYTES := 25824
pub fn codegen.iq2_table() List[int]  ## The table's bytes, in order.
pub codegen.IQ3_GRID_XXS := ...
pub codegen.IQ3_GRID_S := ...
pub codegen.IQ1_GRID_S := ...
pub codegen.IQ3_TAB_XXS := 0
pub codegen.IQ3_TAB_S := 1024
pub codegen.IQ1_TAB_S := 3072
pub codegen.IQ1_TAB_DELTA := 19456
pub codegen.IQ3_TAB_SPREAD := 19472
pub codegen.IQ3_TAB_BITS := 19504
pub codegen.IQ3_TAB_QH := 19536
pub codegen.IQ1_TAB_SH := 19600
pub codegen.IQ1_TAB_DBIT := 19664
pub codegen.IQ1_TAB_QSHUF := 19728
pub codegen.IQ1_TAB_QMUL := 19760
pub codegen.IQ1_TAB_QMASK := 19888
pub codegen.IQ3_TAB_BYTES := 19920
pub fn codegen.iq3_table() List[int]  ## The table's bytes, in order.
pub fn codegen.split_edges(mir.Func) mir.Func  ## Split each branch or switch edge that passes arguments: the new block
pub fn codegen.block_order(mir.Func) List[int]  ## The blocks in reverse postorder from the entry.
pub fn codegen.f64_bits(float) int  ## Float constants in a 64-bit pattern, computed with exact float scaling
pub fn codegen.split_for_calls(mir.Func) mir.Func  ## Values that cross calls are copied where the calls begin (ADR 0625).
pub fn codegen.wrap_block(mir.Func, List[int], mir.Doms, List[int]) int  ## The deepest block, other than the entry, that dominates every block in
pub fn codegen.div_magic(int) List[int]  ## Division by the constant `d` (3 <= d < 2^31) with a multiply, after
```

trimmed to fit 2000 tokens (~1673); dropped: private items, doc comments, parameter names, members, contracts and examples (docs past their first sentence)
