# compiler: ptx

## ptx
```
pub ptx.MARK := "/* ptx:\n"  ## The marker of the PTX block (the runtime's gcu_ptx_at looks for it).
pub fn ptx.attach(source str) str  ## `source` with the PTX of its SPIR-V module, when it has one the translator takes.
pub error struct ptx.PtxError
    pub why str
pub impl ToStr for ptx.PtxError
    pub fn to_str(self) str
pub fn ptx.from_spirv(words List[int]) str ! ptx.PtxError [fail]  ## The PTX of the SPIR-V module `words` (std.gpu.58): one kernel, `ail_kernel`. A `PtxError` names the first construct
pub fn ptx.from_spirv_for(words List[int], cc int) str ! ptx.PtxError [fail]  ## `from_spirv` for a device of compute capability `cc` (75 for 7.5; 0 any): it picks the tensor-core instructions of the
pub fn ptx.from_spirv_block(words List[int], cc int) str ! ptx.PtxError [fail]  ## `from_spirv_for` with the arguments in device memory (std.gpu.58, ADR 1661): the entry's one parameter is the address
```

trimmed to fit 2000 tokens (~324); dropped: private items
