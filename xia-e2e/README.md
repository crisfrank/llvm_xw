# XIA 端到端测试

这个目录是独立的 LLVM lit 测试套件，收集跨编译器与 runtime 边界的
`.cu`、`.ll` 和 `.mir` 用例。测试产生的临时文件默认写到
`build/xia-e2e`，不会写进源码目录。

运行全部测试：

```bash
build/release/bin/llvm-lit -sv xia-e2e
```

只运行首个异构用例：

```bash
build/release/bin/llvm-lit -sv xia-e2e/test.cu
```

默认目录约定：

- LLVM 工具：`build/release/bin`；
- host Clang：`install/release/bin/clang++`；
- runtime 源码：同级项目 `../xrt`；
- runtime 库：`../xrt/build/libxia_sim_runtime.a`。

可分别用 `XIA_LLVM_TOOLS_DIR`、`XIA_CLANGXX`、`XIA_XRT_ROOT` 和
`XIA_SIM_RUNTIME_LIBRARY` 覆盖。`%xiasimcc`、`%llc`、`%FileCheck` 和
`%xrt-root` 已作为 lit substitution 提供给后续用例。

`test.cu` 同时包含 host 代码和 `__global__` kernel，覆盖分配、H2D/D2H
拷贝、launch、同步与结果校验。当前它验证的是 xrt 的
`host-reference-v1` bring-up 路径，并不表示 XIA 后端已经生成或执行了 XIA
指令；测试会检查 trace，避免混淆这两种执行路径。

失败时按层定位：

1. `xiasimcc` 变换或 host 编译失败：检查 `../xrt/tools/xiasimcc.py` 和
   `../xrt/include`；
2. CUDA API、launch、同步或结果错误：检查 `../xrt/src`，并先运行
   `ctest --test-dir ../xrt/build --output-on-failure`；
3. 后续 `.ll`/`.mir` codegen 错误：检查 `llvm/lib/Target/XIA`。


## Kernel printf 用例

`printf.cu` 验证 kernel 和 `__device__` helper 中的 `printf` 经 `xiasimcc`
改写后进入 xrt 缓冲，并在 `cudaDeviceSynchronize` 时按 HostRef work-item 顺序输出：

```bash
build/release/bin/llvm-lit -sv xia-e2e/printf.cu
```

该用例同时检查 trace 中的 `engine=host-reference-v1`。因此它证明的是当前 xrt
bring-up 路径已经具备 kernel printf 语义，不证明 XIA LLVM 后端已生成、装载或执行
XIA 指令。
