# compiler: spirv

## spirv
```
pub spirv.MARK := "// spirv:"  ## The marker of a SPIR-V module appended to the MSL source as a comment line, then the module's words as 8 hex
pub spirv.NONE := "// spirv-none: "  ## The marker of the reason there is no module, so the Vulkan host can say why it declines (`AIL_PAR_LOG`).
pub spirv.LOCAL := 64  ## Threads of a workgroup, and the workgroups of one row of a dispatch: the thread number is `x + y * 2097152` of the
pub spirv.ROW_THREADS := 2097152
pub fn spirv.kernel_words(k msl.Kernel, f ast.FnDecl, var str, decls Map[str, Map[str, str]]) (List[int], str)  ## The SPIR-V words of the kernel of `f` for `[f(.., var, ..) par for var in 0..n]`, whose MSL kernel `k` gives the
pub fn spirv.attach(k msl.Kernel, f ast.FnDecl, var str, decls Map[str, Map[str, str]]) str  ## The MSL source of `k` with the SPIR-V module of the same kernel appended as a comment line (`MARK`, then 8 hex
```

trimmed to fit 2000 tokens (~339); dropped: private items
