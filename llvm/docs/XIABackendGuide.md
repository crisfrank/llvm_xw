# XIA LLVM 后端：从零理解、构建与演进指南

> 本文面向第一次接触编译器、LLVM、指令集和模拟器的读者。阅读时不要求具备编译器开发经验。
>
> **最重要的现状说明：XIA v0 是一个“后端最小骨架”，不是可运行的 SIM。**
> 它目前能让 LLVM 认识 `xia64-xia-none`，并把一个无参数、无返回值的空函数输出成包含 `ret` 的 XIA 汇编文本。它还没有指令二进制编码、可执行文件、链接器、模拟器或 `printf`。

---

## 1. 先给结论：现在建立的是什么

当前阶段建立的是一个名为 **XIA** 的 LLVM 实验性目标后端。它解决的是下面这个非常小、但很关键的问题：

> “LLVM 能否把一小段与具体机器无关的 LLVM IR，交给 XIA 后端，并得到 XIA 自己定义的汇编文本？”

当前答案是“可以”，但输入被刻意限制为：

```llvm
define void @empty() {
entry:
  ret void
}
```

期望输出中至少出现：

```asm
empty:
        ret
```

这一步的价值不是运行程序，而是证明最基础的编译链已经接通：

```text
LLVM IR
   │
   ▼
XIA TargetMachine
   │
   ▼
XIA 指令选择
   │
   ▼
XIA 机器指令 RET
   │
   ▼
XIA 汇编打印
   │
   ▼
文本 "ret"
```

这是后续定义真实 ISA、生成二进制、开发 SIM、支持普通程序以及实现 `printf` 的地基。

为什么不一开始就做完整功能？因为编译器后端、二进制格式、链接器、运行时和模拟器是几个不同系统。如果一次性全部加入，出现错误时很难判断问题究竟来自哪一层。先让一条最短路径工作，之后每次只增加一个能力，才容易定位和验证。

---

## 2. “kernel”在不同场景中不是同一个概念

“kernel”这个词至少有两种常见含义。它们都叫 kernel，但角色完全不同。

| 场景 | “kernel”指什么 | 是否拥有操作系统权限 | 如何打印 |
|---|---|---:|---|
| 裸机程序 | 直接运行在机器上的程序，没有操作系统 | 不适用；它自己掌控机器 | UART、内存映射设备、半主机、调试器或自定义缓冲区 |
| OS kernel | 操作系统内核，例如 Linux kernel | 是，运行在高权限级别 | 内核日志缓冲区、串口或设备驱动，不能直接依赖用户态 libc |
| GPU/加速器 kernel | 在 GPU 或加速器上并行执行的计算函数 | 通常不是 OS 内核，也不管理整个系统 | 设备侧输出缓冲区，或由驱动/主机运行时收集 |

### 2.1 裸机程序与 OS kernel

裸机表示机器上没有操作系统。程序启动后直接控制处理器和设备。因为没有操作系统，也没有标准输出设备的统一抽象，所以普通 C 程序中的 `printf` 不会自动可用。

OS kernel 是操作系统本身的核心部分。它虽然有更高权限，但也不能直接使用普通用户程序的 libc `printf`。内核通常有自己的日志系统，例如将格式化文本写入环形缓冲区，再由串口或用户态工具读取。

因此，“没有操作系统”并不等于“不能打印”，而是意味着必须自己规定：

1. 字符最终写到哪里；
2. 用哪条指令或哪个内存地址把字符交出去；
3. 是立即显示，还是先写入缓冲区；
4. 多个执行单元同时打印时如何排序。

### 2.2 GPU/加速器 kernel

GPU kernel 更接近“被大量线程并行调用的计算函数”。它通常由 CPU 上的主机程序提交给设备执行，不是操作系统内核。

GPU 上的 `printf` 往往不是直接操作终端。常见做法是：

1. 每个工作线程把格式化参数或文本写入设备内存中的输出缓冲区；
2. kernel 执行结束或缓冲区刷新时，由驱动或主机运行时读取；
3. 主机程序再把内容打印到终端。

并行环境还会带来顺序问题：多个线程同时打印时，输出顺序可能不确定。

### 2.3 XIA 应该如何定位

XIA 当前最合适的定位是：

> **一个由软件规范定义、由软件模拟器执行的虚拟目标 ISA。**

它可以在未来具备加速器风格，也可以先从简单的单核标量机器开始。两者都不影响“建立 LLVM 后端”这件事，但会深刻影响后面的 ISA、内存模型、线程模型和 `printf` 设计。

LLVM 后端描述的是“目标机器的规则”，并不自动决定 XIA 是 OS 内核、裸机 CPU，还是 GPU kernel。真正决定这些性质的是后续写下的 XIA ISA、执行模型、ABI、运行时和 SIM 规范。

---

## 3. 个人开发者完全不需要 ASIC

ASIC 是把某种硬件设计制造成真实芯片。LLVM 后端并不要求目标必须存在实体芯片。后端只需要一份足够明确的“目标机器合同”，也就是 ISA 和 ABI。

可以把三者理解为：

```text
                 同一份 XIA ISA/ABI 规范
                    ▲             ▲
                    │             │
             LLVM XIA 后端      XIA SIM
             负责“生成指令”    负责“执行指令”
```

- LLVM 后端回答：“这段程序应该变成哪些 XIA 指令？”
- SIM 回答：“这些 XIA 指令执行后，寄存器和内存如何变化？”
- ISA/ABI 规范是两边共同遵守的合同。
- ASIC 只是未来可能存在的另一种 ISA 实现，不是开发编译器的前置条件。

对于个人项目，完全可以永远只有 SIM。此时 SIM 就是 **XIA 的参考机器（reference machine）**。只要满足下面几点，这仍然是一套完整而严谨的体系：

1. ISA 文档明确规定每条指令的行为；
2. 指令编码固定并有版本；
3. SIM 对同一输入给出确定、可测试的结果；
4. LLVM 后端输出与 ISA 文档一致的机器码；
5. 编译器测试和 SIM 测试互相校验。

甚至可以把“硬件上是否容易实现”放到较低优先级，先选择简单、容易验证的软件语义。

需要特别注意：仓库中的 `LLVM_ENV=SIM` 只是项目构建脚本使用的环境标签。一个变量叫 `SIM`，并不会自动产生模拟器，也不会改变 LLVM 指令语义。真正的 SIM 必须另行设计和实现。

---

## 4. LLVM 工具链各部分是什么关系

一个较完整的编译和运行流程如下：

```text
C/C++ 源代码
    │
    │  Clang 前端：理解 C/C++ 语法和类型
    ▼
LLVM IR
    │
    │  LLVM 优化器：做与具体机器大体无关的优化
    ▼
XIA LLVM 后端
    │
    │  指令选择、寄存器分配、栈帧处理、汇编打印
    ▼
XIA 汇编文本（.s）
    │
    │  XIA 汇编器
    ▼
XIA 目标文件（.o，通常采用 ELF 容器）
    │
    │  XIA 链接器，例如未来的 LLD XIA 支持
    ▼
XIA 可执行映像
    │
    │  XIA SIM 装载并解释/执行指令
    ▼
程序运行结果
```

这些模块的职责不能互相替代：

- **前端（Front End）**：把 C、C++ 等高级语言翻译成 LLVM IR。Clang 是 LLVM 项目中的 C/C++ 前端。
- **LLVM IR**：一种通用的中间语言。它不是 x86 指令，也不是 XIA 指令。
- **后端（Back End）**：把 LLVM IR 变成某一种目标机器的指令。XIA 后端属于这一层。
- **汇编器（Assembler）**：把人可读的汇编文本变成有固定编码的二进制指令和目标文件。
- **链接器（Linker）**：把多个目标文件和库组合起来，解析函数地址及重定位，形成最终映像。
- **SIM（Simulator）**：装载最终映像，维护寄存器、内存和程序计数器，逐条执行 XIA 指令。
- **运行时/库（Runtime/Library）**：提供启动代码、内存函数、格式化输出等功能。`printf` 通常主要属于这一层，而不是一条编译器指令。

### 4.1 ABI、对象文件和 SIM 到底是什么

#### ABI：二进制世界共同遵守的规矩

ABI 是 Application Binary Interface，中文通常叫“应用二进制接口”。API 规定源代码怎样调用函数；ABI 规定源代码被编译以后，机器码之间怎样合作。

一份 ABI 至少要回答：

- 函数的第 1、2、3 个参数放在哪些寄存器，放不下时怎样放到栈上；
- 返回值放在哪个寄存器；
- 哪些寄存器由调用者保存，哪些由被调用者保存；
- 栈向高地址还是低地址增长，调用点必须对齐到多少字节；
- `char`、`int`、`long`、指针分别有多宽；
- 结构体怎样排布，函数和全局变量怎样命名。

如果编译器、库和 SIM 对 ABI 的理解不同，程序可能可以链接，却在函数调用时读到错误参数。XIA v0 目前只有 DataLayout 和一个空的 `void(void)` 返回路径，还没有完整 ABI。

#### 对象文件：已经有机器码，但还没有连接完成的零件

`.o` 对象文件不是纯汇编文本，也通常不是可直接运行的程序。它是一个二进制容器，通常包含：

- `.text`：机器指令；
- `.rodata`：只读常量和字符串；
- `.data`：有初始值的可写全局数据；
- `.bss`：启动时清零的数据；
- 符号表：记录函数和变量名字；
- relocation（重定位）：记录“这个地址目前不知道，链接时再填写”。

ELF 是 Linux、许多裸机工具链和嵌入式平台常用的一种对象文件容器规范。所谓“ELF 风格汇编身份”，是说当前 XIA 汇编会使用 `.text`、`.globl`、`.type`、`.section` 等 ELF 习惯，并使用 ELF 的符号改名规则；它不等于已经实现了把 `RET` 编码成字节的 ELF `.o` 写入器。

#### SIM：用软件实现的一台 XIA 机器

SIM 是 Simulator。它本身是运行在你的 x86-64 电脑上的普通程序，但内部保存一套虚拟的 XIA 状态：

- 64 位 XIA 寄存器；
- 程序计数器 PC；
- XIA 内存；
- Big Endian 的 load/store 规则；
- 指令译码和执行逻辑；
- 字符输出等虚拟设备。

最小 SIM 会不断重复“取指令 → 译码 → 执行 → 更新 PC”。个人开发者首先适合实现功能级 SIM：重点是每条指令算得对，不模拟流水线每个时钟周期。以后如果研究性能，再增加 cycle-accurate（周期精确）模型。没有 ASIC 完全不妨碍 XIA 成为一套完整架构；ISA 文档是规范，功能级 SIM 是可执行的参考实现。

### 4.2 当前 XIA v0 覆盖到哪里

目前只覆盖：

```text
手写 LLVM IR → XIA 后端 → XIA 汇编文本
```

目前不覆盖：

```text
C/C++ → XIA LLVM IR
XIA 汇编 → 二进制目标文件
多个目标文件 → XIA 可执行映像
XIA 可执行映像 → SIM 运行
运行中的程序 → printf 输出
```

所以看到 `ret` 汇编，表示“后端管线的第一段已经接通”，不表示 XIA 程序已经可以运行。

---

## 5. x86 主机与 XIA 目标不是一回事

你现在使用的电脑大概率是 x86-64。它有两个角色：

1. **主机（host）**：运行 `cmake`、`ninja`、`llc` 和未来的 XIA SIM；
2. **目标（target）**：`llc` 要为其生成代码的机器，这里是 XIA。

例如：

```text
x86-64 Windows/WSL 主机
        │
        │ 运行 x86-64 版本的 llc
        ▼
llc -mtriple=xia64-xia-none
        │
        │ 生成代码
        ▼
XIA 汇编文本
```

`llc` 自己仍然是 x86-64 程序，但它内部包含 XIA 后端，因此可以输出 XIA 指令。这叫 **交叉编译（cross compilation）**。

不要把“构建 x86 主机上的 LLVM 工具”和“生成 XIA 目标代码”混在一起：

- CMake 中保留 `X86` 后端，是为了仍可用同一套工具生成和比较本机 x86 代码；`llc` 这个程序本身能在 x86 主机运行，是宿主 C++ 编译器决定的，并不依赖把 X86 后端编进 `llc`；
- `LLVM_EXPERIMENTAL_TARGETS_TO_BUILD=XIA`，是为了把 XIA 后端编译进这些工具；
- `llc -mtriple=xia64-xia-none`，才是选择 XIA 作为本次代码生成目标。

---

## 6. XIA v0 的临时机器合同

XIA 尚未有完整 ISA，因此 v0 必须先采用一份最小、明确、可替换的临时合同。这里的每一项都不是在宣称“未来芯片就应该这样”，只是为了让 LLVM 的第一条代码生成路径有确定答案。

### 6.1 Target Triple：`xia64-xia-none`

Target Triple 是 LLVM 用来描述目标平台的字符串。这里分为：

- `xia64`：架构名称，表示 XIA 的 64 位 ISA；
- `xia`：厂商名称，表示由你自己的 XIA 硬件/平台生态定义；
- `none`：没有操作系统。

因此：

```text
xia64-xia-none
```

表示“XIA64 架构、XIA 自有厂商、无操作系统”。只写 `xia64` 也能选择架构，但完整 Triple 会把 ISA、厂商和操作系统三个维度固定下来，后续定义 ABI、Clang TargetInfo 和链接行为时更清楚。

Triple 中的 vendor 并不一定等于实际晶圆制造厂。LLVM 已有的 vendor 包括 `apple`、`pc`、`ibm`、`nvidia`、`amd`、`intel`、`meta` 等，其中有些代表公司，有些代表平台生态。这里新增 `xia` vendor，是为了表达“这是你控制的硬件和软件平台”。

### 6.2 位宽、端序与文件格式身份

XIA v0 现在定义为：

- 64 位目标；
- 大端序（big-endian）；
- 默认文件格式身份为 ELF；
- 指针宽度为 64 位；
- 栈的自然对齐为 64 位，即 8 字节。

“64 位”主要回答寄存器和地址能容纳多少二进制位；“大端/小端”回答多字节数据写入内存时，各字节按什么顺序排列。两者互不等价。

以 32 位数 `0x12345678` 存到地址 `0x1000` 为例：

| 地址 | Big Endian | Little Endian |
|---|---:|---:|
| `0x1000` | `0x12` | `0x78` |
| `0x1001` | `0x34` | `0x56` |
| `0x1002` | `0x56` | `0x34` |
| `0x1003` | `0x78` | `0x12` |

Big Endian 把最高有效字节放在最低地址，阅读顺序更接近十六进制写法；Little Endian 把最低有效字节放在最低地址。寄存器内部通常只被看作一个完整的 64 位数，只有在 load/store、指令编码、网络或文件格式读取时，字节顺序才显现出来。

“默认 ELF”目前只表示 Triple 和对象文件 lowering 采用 ELF 语义。**它不代表 v0 已经能生成 `.o` 文件。** 真正的 ELF 目标文件输出还需要指令编码器、汇编后端、修正项和对象写入器。

### 6.3 DataLayout

XIA v0 的 DataLayout 是：

```text
E-m:e-p:64:64-i64:64-n64-S64
```

可以逐段理解：

| 片段 | 含义 |
|---|---|
| `E` | 大端序；大写 `E` 与小写 `e` 的含义不同 |
| `m:e` | 使用 ELF 风格的符号改名规则 |
| `p:64:64` | 默认地址空间中的指针为 64 位，ABI 对齐为 64 位，即 8 字节 |
| `i64:64` | 64 位整数的 ABI 对齐为 64 位 |
| `n64` | 当前只声明 64 位为目标的原生整数运算宽度 |
| `S64` | 栈的自然对齐为 64 位，即 8 字节 |

为什么 v0 就需要 DataLayout？LLVM IR 中的指针大小、结构体布局和对齐都依赖它。即使当前测试函数没有参数和局部变量，目标后端也不能对这些基础规则保持含糊。

这里选择 `64` 的原因是你已经明确 XIA 是 64 位架构；选择 `E` 是你明确要求 Big Endian；选择 `m:e` 是因为当前后端采用 ELF 风格的 section、symbol 和对象文件 lowering；选择 `S64` 是最小的 64 位自然栈对齐。它仍不是最终 ABI：如果以后决定栈必须 16 字节对齐，应把它升级为 `S128` 并同步调用约定。

### 6.4 临时寄存器

XIA v0 只声明两个物理寄存器：

| 寄存器 | 暂定用途 | 当前状态 |
|---|---|---|
| `R0` | 普通 64 位寄存器 | 可分配 |
| `SP` | 64 位栈指针 | 保留，不分配给普通值 |

两者都属于 `GPR64` 寄存器类。`GPR` 是 General-Purpose Register（通用寄存器），`64` 表示每个寄存器可承载 64 位整数或地址。

这不是最终寄存器设计。两个物理寄存器中只有 `R0` 能保存普通计算结果，因此远远不能支持实用程序。v0 只用它验证 LLVM 寄存器模型能够建立；下一版 ISA 应设计例如 `R0`～`R31`、独立 `SP`、程序计数器 `PC`，以及可能的返回地址寄存器 `LR`。

“R0 可分配”是说 LLVM 的寄存器分配器可以把编译过程中的临时值或虚拟寄存器映射到物理寄存器 `R0`。“SP 保留”是说寄存器分配器不允许拿它保存普通计算结果，因为它将来负责指向当前栈顶。`SP` 仍属于 `GPR64`，是为了表明它的宽度和可参与的地址运算类型也是 64 位。

### 6.5 唯一机器指令：`RET`

XIA v0 只有一条抽象机器指令：

```asm
ret
```

它被标记为：

- 返回指令；
- 基本块终结指令；
- 控制流屏障；
- 不读内存；
- 不写内存。

目前没有定义：

- `RET` 的 opcode 数值；
- 指令占几个字节；
- 返回地址保存在寄存器还是栈中；
- 顶层程序执行 `RET` 时 SIM 应该退出、报错还是跳到某个哨兵地址。

因此 v0 的 `RET` 只能打印为文本，不能被真实执行。上述问题必须在 ISA v1 规范中回答。

### 6.6 唯一支持的函数形状：`void(void)`

当前仅支持：

```c
void function(void);
```

也就是：

- 没有参数；
- 没有返回值；
- 不是可变参数函数；
- 函数内部不调用其他函数；
- 不使用栈帧；
- 函数体最终只需要返回。

不符合条件时，后端会主动报告类似下面的错误：

```text
XIA v0 only supports void(void) functions
```

这种“明确拒绝”是有意设计，不是缺陷。对一个尚未定义 ABI 的目标，报错比悄悄生成错误代码更安全。

### 6.7 当前只支持汇编文本

当前有效目标是：

```text
-filetype=asm
```

当前不应期待：

```text
-filetype=obj
```

因为 `.o` 需要稳定的指令位编码，而 XIA v0 尚未定义编码。此时强行输出一串任意字节，会把临时选择伪装成 ISA 标准，日后非常难修改。

---

## 7. XIA 后端各文件分别负责什么

XIA 后端主体位于：

```text
llvm/lib/Target/XIA/
```

理解这些文件时，可以先记住两类代码：

1. `.td` 是 TableGen 的声明式描述；
2. `.h/.cpp` 是控制编译流程和处理特殊逻辑的 C++ 代码。

### 7.1 TableGen 是什么

后端中存在大量机械、重复的数据，例如：

- 每个寄存器的编号和名称；
- 每条指令的操作数；
- LLVM 节点与机器指令之间的匹配模式；
- 汇编文本打印规则；
- CPU feature 信息。

LLVM 使用一个叫 **TableGen** 的工具读取 `.td` 文件，在构建目录中生成 `.inc` C++ 片段。这样同一份指令描述可以服务于指令选择、汇编打印和元数据查询。

重要规则：

> 只编辑源码目录中的 `.td`、`.h` 和 `.cpp`。不要手工编辑构建目录里自动生成的 `XIAGen*.inc`，因为下次构建会覆盖它们。

### 7.2 全局注册文件

这些文件不在 XIA 目录中，但负责让 LLVM 全局认识 XIA。

| 文件 | 职责 | 为什么需要 |
|---|---|---|
| `llvm/include/llvm/TargetParser/Triple.h` | 增加 `Triple::xia64` 架构枚举 | 没有枚举，LLVM 内部无法用统一类型表示 XIA |
| `llvm/lib/TargetParser/Triple.cpp` | 解析和打印 `xia64`，声明 64 位、大端、XIA vendor 和 ELF 等性质 | 让字符串 `xia64-xia-none` 能被识别，并回答基础平台问题 |
| `llvm/lib/TargetParser/TargetDataLayout.cpp` | 返回 XIA 的 DataLayout | 让 IR 布局与后端使用同一组宽度和对齐规则 |
| `llvm/CMakeLists.txt` | 把 XIA 加入实验性目标列表 | 允许用 CMake 选项显式构建 XIA，但不强迫所有 LLVM 用户构建它 |

XIA 被放进 experimental targets，而不是默认稳定目标，是因为 ISA 和 ABI 仍会变化。这是对成熟度的准确表达。

### 7.3 `llvm/lib/Target/XIA/CMakeLists.txt`

这个文件告诉 CMake：

- 运行哪些 TableGen 生成任务；
- 编译哪些 XIA C++ 文件；
- 链接哪些 LLVM 组件；
- 继续进入 `MCTargetDesc` 和 `TargetInfo` 子目录。

生成文件包括寄存器信息、指令信息、DAG 指令选择器、汇编打印器、SDNode 信息和 subtarget 信息。

### 7.4 顶层描述文件

| 文件 | 职责 |
|---|---|
| `XIA.td` | 汇总寄存器和指令描述，声明 `generic` 处理器、汇编写出器和 XIA Target |
| `XIARegisterInfo.td` | 声明 `R0`、`SP`、`GPR64` 和空的 callee-saved 集合 |
| `XIAInstrInfo.td` | 声明目标专用返回节点 `XIAISD::RET` 和机器指令 `RET`，并规定汇编文本为 `ret` |
| `XIA.h` | 放置后端各 C++ 模块之间共享的初始化和 pass 接口声明 |

`XIAISD::RET` 与 `XIA::RET` 不是同一个层次：

- `XIAISD::RET` 是指令选择过程中的目标专用 DAG 节点；
- `XIA::RET` 是已经选择完成的 XIA 机器指令。

### 7.5 目标机器与 subtarget

| 文件/类 | 职责 |
|---|---|
| `XIATargetMachine.h/.cpp` / `XIATargetMachine` | XIA 后端的总入口，绑定 DataLayout、ELF lowering、subtarget 和代码生成 pass |
| `XIASubtarget.h/.cpp` / `XIASubtarget` | 表示某个 CPU 型号和 feature 组合；v0 只有 `generic` |
| `TargetInfo/XIATargetInfo.h/.cpp` | 创建并注册全局 `Target` 对象，让 `llc` 的目标列表中出现 `xia` |

可以把 `XIATargetMachine` 理解成“XIA 后端项目经理”：它不亲自做每项工作，但决定使用哪些模块、以什么顺序执行。

Subtarget 用于同一个 ISA 下的不同 CPU 版本，例如未来可能出现：

```text
generic
xia-v1
xia-v2
```

v0 只有 `generic`，先保留标准扩展位置。

### 7.6 指令选择与 lowering

| 文件/类 | 职责 |
|---|---|
| `XIAISelLowering.h/.cpp` / `XIATargetLowering` | 把调用约定、参数、返回等通用 LLVM 语义转换为 XIA 目标语义 |
| `XIAISelDAGToDAG.cpp` / `XIADAGToDAGISel` | 使用 TableGen 模式把 SelectionDAG 节点选成具体 XIA 机器指令 |
| `XIASelectionDAGInfo.h/.cpp` / `XIASelectionDAGInfo` | 提供 XIA 目标专用 SelectionDAG 节点的描述信息 |

对于当前唯一函数，关键变化是：

```text
LLVM IR: ret void
    │
    ▼
通用 SelectionDAG 返回语义
    │  XIAISelLowering::LowerReturn
    ▼
目标节点 XIAISD::RET
    │  TableGen 指令匹配
    ▼
机器指令 XIA::RET
```

这里采用 SelectionDAG，而没有从 GlobalISel 开始，是因为对于只有一条指令的教学型后端，SelectionDAG 所需的最小组件更直接，也有很多成熟 LLVM 后端可供参考。

### 7.7 寄存器、指令和栈帧支持类

| 文件/类 | 职责 | v0 行为 |
|---|---|---|
| `XIARegisterInfo.h/.cpp` / `XIARegisterInfo` | 告诉 LLVM 哪些寄存器保留、哪些由调用者/被调用者保存、如何处理 frame index | 保留 `SP`；遇到真实栈帧就明确报错 |
| `XIAInstrInfo.h/.cpp` / `XIAInstrInfo` | 提供机器指令元数据和寄存器信息入口 | 使用 TableGen 生成的最小实现 |
| `XIAFrameLowering.h/.cpp` / `XIAFrameLowering` | 生成函数序言/尾声、调整栈指针 | 只接受空栈帧；需要栈空间时明确报错 |

为什么 v0 还要有 FrameLowering？LLVM 的完整代码生成流程会询问目标如何处理函数栈帧。即使正确答案暂时是“只支持空栈帧”，也需要一个模块明确给出这个答案。

### 7.8 汇编输出与 MC 层

| 文件/类 | 职责 |
|---|---|
| `XIAAsmPrinter.cpp` / `XIAAsmPrinter` | 把 LLVM 的 `MachineInstr` 转成较低层的 `MCInst` |
| `MCTargetDesc/XIAInstPrinter.h/.cpp` / `XIAInstPrinter` | 把 `MCInst` 打印成人可读的 XIA 汇编文本 |
| `MCTargetDesc/XIAMCAsmInfo.h/.cpp` / `XIAMCAsmInfo` | 规定注释符号、数据伪指令、ELF section 等汇编文本习惯 |
| `MCTargetDesc/XIAMCTargetDesc.h/.cpp` | 创建并向 LLVM 注册 MC 指令、寄存器、subtarget 和打印器 |
| `MCTargetDesc/CMakeLists.txt` | 构建 `LLVMXIADesc` 组件 |

这里有两个名字很像的打印器：

- `XIAAsmPrinter` 负责从代码生成层走到 MC 层；
- `XIAInstPrinter` 负责把 MC 层指令写成字符。

它们的分层是有价值的。未来对象文件编码器也会消费 MC 层的 `MCInst`，但不会使用文本打印结果。

### 7.9 当前刻意不存在的文件

成熟后端通常还有下列模块，但 XIA v0 暂时没有：

- `MCCodeEmitter`：把 `MCInst` 编成机器码字节；
- `AsmBackend`：处理 fixup、relaxation 和对象写出规则；
- `ELFObjectWriter`：写 XIA ELF relocation 和 machine 类型；
- `AsmParser`：把手写 XIA 汇编解析成 `MCInst`；
- `Disassembler`：把机器码反汇编为 XIA 指令；
- Clang `TargetInfo`：规定 XIA 上 C/C++ 的类型宽度、宏和约束；
- LLD XIA relocation：链接 XIA 目标文件；
- XIA SIM：执行 XIA 指令。

它们不是被忘记了，而是必须等 ISA 的位编码和 ABI 确定后才能正确实现。

---

## 8. 从零建立 XIA v0 的步骤，以及每一步为什么这样做

下面按依赖顺序解释当前实现路线。实际编码时可以在相邻步骤之间来回调整，但概念上不应跳过。

### 步骤 1：先写最小合同

先决定：

- 架构名是 `xia`；
- Triple 是 `xia64-xia-none`；
- 确定 64 位、大端、ELF；
- 暂定 DataLayout；
- 只定义 `R0`、`SP` 和 `RET`；
- 只接受 `void(void)`；
- 只输出 `.s`。

为什么先写合同：LLVM 的各个模块会分别询问指针宽度、端序、寄存器类型和返回方式。如果没有统一答案，不同文件很容易作出互相冲突的假设。

### 步骤 2：让 Triple 系统认识 `xia`

在 `Triple.h` 和 `Triple.cpp` 中注册架构名、位宽、端序和默认文件格式。

验收方式：

- `Triple("xia64-xia-none").getArch()` 得到 `Triple::xia64`；
- 指针宽度查询得到 32；
- 小端查询为 false，Big Endian 变体仍为 `xia64`；
- 默认对象格式查询为 ELF。

为什么先做 Triple：后端注册、DataLayout 和命令行 `-mtriple` 都以 Triple 为入口。

### 步骤 3：把 XIA 列为实验性目标

在 LLVM CMake 的实验性目标列表中加入 `XIA`。

构建时使用：

```text
-DLLVM_EXPERIMENTAL_TARGETS_TO_BUILD=XIA
```

为什么不用默认目标列表：XIA 还没有稳定 ISA，显式开启可以减少对其他 LLVM 构建的影响，也能准确表达成熟度。

### 步骤 4：注册 TargetInfo

`XIATargetInfo.cpp` 创建 XIA 的 `Target` 单例并注册名称和描述。

验收方式：

```bash
llc --version
```

的 Registered Targets 中出现 `xia`。

为什么这一步独立存在：Triple 只表示一个平台名称；Target Registry 还需要把这个名称关联到实际后端实现。

### 步骤 5：用 TableGen 声明寄存器和指令

在 `.td` 文件中声明 `R0`、`SP`、`GPR64`、`XIAISD::RET` 和 `XIA::RET`。

为什么用 TableGen：寄存器和指令元数据会被多个组件复用，手写多份 C++ 表格很容易产生不一致。

### 步骤 6：建立 TargetMachine 和 Subtarget

`XIATargetMachine` 把 DataLayout、对象文件 lowering、subtarget 和代码生成 pass 组装起来。`XIASubtarget` 暂时只支持 `generic`。

为什么需要它们：`llc` 找到 XIA Target 后，必须得到一个真实的 TargetMachine，才能启动代码生成管线。

### 步骤 7：定义返回 lowering

`XIATargetLowering::LowerReturn` 把 `ret void` 转换成目标节点 `XIAISD::RET`，同时拒绝尚未定义的参数、返回值、可变参数和函数调用。

为什么主动拒绝：函数参数如何传递、返回值放哪里，都属于 ABI。ABI 还没定义时猜一个实现，会让测试通过却生成语义错误的代码。

### 步骤 8：把目标节点选择成机器指令

TableGen 模式把 `XIAISD::RET` 选择为 `XIA::RET`。

为什么要分两层：lowering 负责表达目标语义，instruction selection 负责选择具体指令。未来一种语义可能对应多种指令序列。

### 步骤 9：提供最小寄存器和栈帧策略

保留 `SP`，只允许空栈帧，任何 frame index 都报错。

为什么不是空实现：静默忽略栈帧会生成看似正常但实际错误的程序。明确报错能保护后续开发。

### 步骤 10：接通汇编打印

`XIAAsmPrinter` 将 `RET` 转成 `MCInst`，`XIAInstPrinter` 根据 TableGen 规则打印 `ret`。

为什么先做文本、不做编码：文本便于人眼检查，不需要过早冻结 opcode 位布局，是验证后端管线成本最低的方法。

### 步骤 11：增加自动测试

至少需要两类测试：

1. Triple/DataLayout 单元测试；
2. `llc` 把空函数输出为 `ret` 的 CodeGen 测试。

还建议保留负向测试，确认有参数或有返回值的函数会明确失败。

为什么测试从 v0 就开始：后续改 ISA 时，测试能区分“有意改变”与“无意破坏”。SIM 时代还可以把同一批小程序用于编译器与模拟器的联合验证。

---

## 9. 在当前 WSL 工作区中配置和构建

以下命令均假定先进入 Ubuntu 24.04 的 WSL 终端，而不是在 Windows PowerShell 中直接调用 Linux 路径。

### 9.1 进入工作区

如果当前在 Windows PowerShell：

```powershell
wsl -d Ubuntu-24.04
```

进入 WSL 后：

```bash
cd /home/xuwen/projects/llvm-xw
pwd
```

`pwd` 应输出：

```text
/home/xuwen/projects/llvm-xw
```

### 9.2 检查构建工具

```bash
cmake --version
ninja --version
clang++ --version
```

如果某个命令不存在，需要先安装对应工具。不要在不清楚目录的情况下删除已有 build 目录。

### 9.3 为什么使用独立构建目录

建议使用：

```text
build/xia
```

而不是复用旧的 `build/release`。LLVM 的 CMake cache 会记住源码版本、启用项目和目标列表。独立目录可以避免旧配置让 XIA “明明写了代码却没有被编译进去”。

### 9.4 配置一个专门验证 XIA 的构建

```bash
cmake -S llvm -B build/xia -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DLLVM_ENABLE_PROJECTS="" \
  -DLLVM_TARGETS_TO_BUILD=X86 \
  -DLLVM_EXPERIMENTAL_TARGETS_TO_BUILD=XIA \
  -DLLVM_ENABLE_ASSERTIONS=ON
```

参数解释：

| 参数 | 作用 | 为什么这样设置 |
|---|---|---|
| `-S llvm` | LLVM 源码目录 | 当前仓库是 monorepo，LLVM 主 CMake 位于 `llvm/` |
| `-B build/xia` | 独立构建目录 | 隔离旧 cache |
| `-G Ninja` | 使用 Ninja | LLVM 增量构建速度较好 |
| `CMAKE_BUILD_TYPE=Release` | 优化构建出的工具 | 首次构建速度和磁盘占用通常比 Debug 更适合个人电脑 |
| `LLVM_ENABLE_PROJECTS=""` | 此次只验证 LLVM 核心，不构建 Clang/LLD | v0 不需要它们，可明显减少构建量 |
| `LLVM_TARGETS_TO_BUILD=X86` | 同时构建 X86 后端 | 便于生成或对比本机 x86 目标代码；若只研究 XIA，它并不是 XIA 语义的一部分 |
| `LLVM_EXPERIMENTAL_TARGETS_TO_BUILD=XIA` | 显式加入 XIA | XIA 属于实验性后端 |
| `LLVM_ENABLE_ASSERTIONS=ON` | 启用内部一致性检查 | 后端早期开发更容易发现错误 |

这里的 `X86` 不会把 XIA 变成 x86。它只是在同一个 `llc` 中保留另一个可选的代码生成后端；XIA 通过单独的 experimental 参数加入。当前仓库的 `LLVM_TARGETS_TO_BUILD` 接受的是 `X86` 这样的 LLVM 目标目录名，不应把 `host` 当作该参数的目标名。

### 9.5 只构建当前需要的工具

```bash
cmake --build build/xia \
  --target llc FileCheck not count llvm-config llvm-readobj \
           TargetParserTests \
  -j 4
```

如果电脑内存较少，把 `-j 4` 改成：

```bash
-j 2
```

首次构建需要较长时间；后续只改少量 XIA 文件时，Ninja 会进行增量构建。

### 9.6 项目构建脚本与 `SIM`

仓库也提供：

```bash
source scripts/env.sh sim release
./scripts/build.sh
```

它适合完整构建/安装工作流，但可能会同时构建 Clang 和 LLD，耗时更多。第一次验证 XIA 后端时，前面的 `build/xia` 隔离命令更容易排错。

再次强调：`source scripts/env.sh sim release` 中的 `sim` 当前主要是环境名称。它不会启动或生成 XIA 模拟器。

---

## 10. 验证 XIA v0 是否真的建立成功

### 10.1 确认自己使用的是新构建的 `llc`

```bash
readlink -f build/xia/bin/llc
build/xia/bin/llc --version
```

请始终先使用完整路径：

```text
build/xia/bin/llc
```

如果直接运行系统中的另一个 `llc`，它不会包含当前源码里的 XIA 后端。

### 10.2 确认目标列表中出现 XIA

```bash
build/xia/bin/llc --version | grep -i xia
```

应该看到与 XIA 64 位大端目标相关的描述。看到这一行说明：

- CMake 选中了 XIA；
- XIA TargetInfo 被编译并注册；
- 当前 `llc` 能找到该目标。

### 10.3 创建最小 LLVM IR

```bash
cat > /tmp/xia-empty.ll <<'EOF'
target triple = "xia64-xia-none"

define void @empty() {
entry:
  ret void
}
EOF
```

这不是 C 代码，而是手写 LLVM IR。当前绕过 Clang，是为了只验证后端。

### 10.4 生成 XIA 汇编

```bash
build/xia/bin/llc \
  -mtriple=xia64-xia-none \
  -filetype=asm \
  -verify-machineinstrs \
  /tmp/xia-empty.ll \
  -o -
```

`-o -` 表示把结果显示在终端，而不是写文件。输出可能包含 `.text`、`.globl`、函数类型和 section 等 ELF 风格指令；最关键的两项是：

```asm
empty:
        ret
```

它们分别证明函数符号被发出，以及 `ret void` 最终选择成 XIA 的 `RET`。

如果想保存：

```bash
build/xia/bin/llc \
  -mtriple=xia64-xia-none \
  -filetype=asm \
  /tmp/xia-empty.ll \
  -o /tmp/xia-empty.s

sed -n '1,120p' /tmp/xia-empty.s
```

### 10.5 运行自动测试

构建目录通常会生成 `llvm-lit`。不过 `llvm-lit` 在运行 CodeGen 测试时还会调用 `FileCheck`、`not`、`count`、`llvm-config` 和 `llvm-readobj` 等辅助工具。为避免测试运行到一半才报告工具缺失，先构建这组已经实际验证过的精确目标：

```bash
cmake --build build/xia \
  --target llc FileCheck not count llvm-config llvm-readobj \
           TargetParserTests \
  -j 4
```

然后运行 XIA CodeGen 测试：

```bash
build/xia/bin/llvm-lit -sv llvm/test/CodeGen/XIA
```

再运行 TargetParser 单元测试：

```bash
build/xia/unittests/TargetParser/TargetParserTests
```

如果希望一次准备更完整的 LLVM 测试依赖，也可以使用：

```bash
cmake --build build/xia --target llvm-test-depends -j 2
```

`llvm-test-depends` 是覆盖范围更完整、但明显更慢的备选。若错误只是提示缺少 `count`、`llvm-config`、`llvm-readobj`、`not` 或 `FileCheck`，优先构建前面列出的精确目标即可，不必先构建整个测试依赖集合。

### 10.6 验证“不支持的功能会被拒绝”

创建一个带整数返回值的函数：

```bash
cat > /tmp/xia-not-yet.ll <<'EOF'
target triple = "xia64-xia-none"

define i32 @not_yet_supported() {
entry:
  ret i32 0
}
EOF
```

运行：

```bash
build/xia/bin/llc \
  -mtriple=xia64-xia-none \
  -filetype=asm \
  /tmp/xia-not-yet.ll \
  -o -
```

当前阶段它应该以非零状态结束，并报告 v0 仅支持 `void(void)`。这是正确结果，证明后端没有为尚未定义的返回值 ABI 猜测错误行为。

### 10.7 不要把 `.o` 失败当作回归

下面的命令目前应当失败：

```bash
build/xia/bin/llc \
  -mtriple=xia64-xia-none \
  -filetype=obj \
  /tmp/xia-empty.ll \
  -o /tmp/xia-empty.o
```

原因不是汇编文本路径坏了，而是 v0 根本没有机器码编码器和 XIA ELF 对象写入器。

---

## 11. 常见问题和排错方法

### 11.1 `No available targets are compatible with triple`

最常见原因：

1. 使用了系统自带的旧 `llc`；
2. 配置时没有传 `LLVM_EXPERIMENTAL_TARGETS_TO_BUILD=XIA`；
3. 修改 CMake 后没有重新配置；
4. 拼写不是大写 CMake 目标 `XIA` 或小写 Triple `xia`。

检查：

```bash
readlink -f build/xia/bin/llc
grep LLVM_EXPERIMENTAL_TARGETS_TO_BUILD build/xia/CMakeCache.txt
build/xia/bin/llc --version | grep -i xia
```

### 11.2 CMake 配置成功，但目标列表没有 XIA

不要立刻修改更多源码。先新建另一个干净构建目录验证 cache：

```bash
cmake -S llvm -B build/xia-check -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DLLVM_ENABLE_PROJECTS="" \
  -DLLVM_TARGETS_TO_BUILD=X86 \
  -DLLVM_EXPERIMENTAL_TARGETS_TO_BUILD=XIA \
  -DLLVM_ENABLE_ASSERTIONS=ON
```

使用新目录比盲目删除旧目录安全。

### 11.3 报错找不到 `XIAGen*.inc`

这通常表示 TableGen 生成规则或 CMake 依赖没有接好。检查：

- `LLVM_TARGET_DEFINITIONS` 是否指向 `XIA.td`；
- 相应 `tablegen(...)` 是否存在；
- `XIACommonTableGen` 依赖是否被 MC 组件引用；
- 是否在修改 CMake 后重新执行了配置。

不要从别处复制一个生成的 `.inc` 进源码目录，这只会掩盖真正的问题。

### 11.4 出现 `XIA v0 only supports void(void) functions`

先看输入函数是否有：

- 参数；
- 非 `void` 返回值；
- 可变参数；
- 函数调用；
- 栈上的局部变量。

只要存在其中之一，当前失败就是预期行为。要支持它们，必须先完成对应 ISA 和 ABI 里程碑。

### 11.5 出现 `XIA v0 does not support stack frames`

说明 LLVM 需要创建栈对象或调整栈指针。当前 `SP` 只有身份，没有序言/尾声指令，也没有 load/store，所以无法正确完成操作。

### 11.6 `-filetype=obj` 报错

这是 v0 的已知边界。需要先完成：

- 指令 bit encoding；
- `MCCodeEmitter`；
- `AsmBackend`；
- XIA ELF machine/relocation 定义；
- `ELFObjectWriter`。

### 11.7 构建太慢或内存不足

降低并行度：

```bash
cmake --build build/xia --target llc -j 2
```

只构建 `llc`，不要一开始运行无目标参数的完整 `cmake --build`。

### 11.8 在 Windows 路径和 WSL 路径之间混乱

推荐所有 LLVM 配置、编译和测试命令都在 WSL 中执行，并使用：

```text
/home/xuwen/projects/llvm-xw
```

不要让一部分 CMake cache 记录 Windows 编译器路径，另一部分记录 Linux 编译器路径。

---

## 12. 为什么当前不做对象编码、Clang、LLD 和 printf

### 12.1 为什么不做机器码/对象文件

对象文件中的指令必须是一组固定字节。例如必须先回答：

- 指令固定 16 位、32 位，还是变长？
- opcode 占哪些 bit？
- 寄存器编号占哪些 bit？
- 立即数是否有符号，范围多大？
- branch offset 相对哪一个 PC 计算？
- 超出范围是否 relaxation？
- XIA 在 ELF 中使用什么 machine 编号？
- 支持哪些 relocation？

这些答案尚不存在。随便填数虽然可能生成 `.o`，却没有可验证的语义。

### 12.2 为什么不做 Clang XIA 前端

Clang 要为目标回答：

- `char`、`short`、`int`、`long`、指针各多宽；
- 类型如何对齐；
- 哪些预定义宏存在；
- 如何传参数和返回值；
- 可变参数 `va_list` 长什么样；
- 是否支持浮点、原子操作、TLS 等。

这些属于 XIA C ABI。v0 只确定了 LLVM DataLayout，并没有完整 C ABI，因此先用手写 LLVM IR 验证后端更诚实。

### 12.3 为什么不做 LLD

链接器必须理解 XIA 目标文件中的 relocation，并知道如何计算：

- 函数调用地址；
- 全局变量地址；
- PC-relative branch；
- GOT/PLT（如果需要）；
- 启动入口和 section 布局。

没有编码和 relocation 规范，就无法实现正确的 XIA 链接。

### 12.4 为什么不做 printf

标准 `printf` 通常是一个库函数，不是“后端加一条打印指令”这么简单。即使只支持 `%d`、`%x`、`%s`，也至少依赖：

- 字符串在内存中的布局；
- load/store；
- 指针运算；
- 整数加减、比较、除法/取余或替代算法；
- branch 和循环；
- 函数调用与返回；
- 栈帧；
- C ABI；
- **可变参数 ABI**；
- 把最终字符送到 SIM 主机终端的输出通道。

如果这些基础都没有，`printf` 即使能被编译，也没有地方运行。

正确顺序是先定义机器和程序如何运行，再定义格式化库和输出设备。

---

## 13. 推荐演进路线与每阶段验收标准

下面是一条适合个人开发者、只面向 SIM 的路线。每个阶段都应当可单独测试、可回退、可解释。

### 里程碑 0：XIA 后端骨架（当前阶段）

范围：

- Triple、64 位、大端、XIA vendor、ELF 身份和 DataLayout；
- `R0`、`SP`、`GPR64`；
- `RET` 汇编文本；
- 仅 `void(void)`；
- 仅 `.ll → .s`。

验收标准：

1. `llc --version` 显示 XIA；
2. `xia64-xia-none` 的 Triple 单元测试通过；
3. 空函数输出 `ret`；
4. 非 `void(void)` 输入明确失败；
5. 不宣称能执行汇编。

### 里程碑 1：冻结 XIA ISA v1 最小规范

在继续编码前，先写一份版本化文档，至少回答：

1. 寄存器数量、编号、每个寄存器的特殊含义；
2. PC 是否对软件可见；
3. 指令长度和对齐；
4. opcode、寄存器字段、立即数字段布局；
5. 大端序在指令和数据上的具体规则；
6. `RET` 从哪里取得返回地址；
7. 顶层程序如何停止：`HALT`、hostcall，还是返回到哨兵地址；
8. 内存地址空间大小、越界和未对齐访问行为；
9. 异常、非法指令和除零行为；
10. ISA 版本如何标记。

建议第一版保持单核、顺序执行，不急于加入 GPU 式线程层次。并行模型会同时影响内存一致性、调度、原子操作和打印顺序。

验收标准：

- 后端作者和 SIM 作者只看规范，就能对每条指令给出相同解释；
- 每个未决定的问题明确标为“未定义”，而不是隐藏在代码里；
- 规范带版本号，例如 `XIA ISA v1.0-draft`。

### 里程碑 2：定义指令编码和对象格式

先给极小指令集合固定编码，例如：

- `NOP`；
- `HALT`；
- `RET`；
- 少量寄存器/立即数移动指令。

LLVM 侧增加：

- `MCCodeEmitter`；
- `AsmBackend`；
- XIA ELF object writer；
- 必要 fixup 和 relocation。

可稍后再加：

- 汇编解析器；
- 反汇编器。

验收标准：

1. 同一条指令总是生成文档规定的字节；
2. `llvm-readobj` 能识别生成的对象基本结构；
3. 编码测试逐 bit 对比预期值；
4. 更改编码必须提升 ISA 版本或明确迁移规则。

### 里程碑 3：最小 XIA SIM

SIM 首先只需要：

- 寄存器文件；
- PC；
- 一块线性内存；
- ELF 或简化映像装载；
- fetch/decode/execute 循环；
- `NOP`、`HALT`、`RET` 等最小语义；
- 非法指令、越界访问的明确错误；
- 可选逐指令 trace。

顶层 `RET` 的语义必须明确。更简单的设计通常是提供独立 `HALT`，由启动代码在程序结束时执行。

验收标准：

1. 固定机器码可以启动并按预期停止；
2. 最终 PC、寄存器和退出状态可断言；
3. 非法 opcode 得到确定错误；
4. 同一测试重复运行结果一致；
5. SIM 行为与 ISA 文档逐项对应。

此阶段完成后，XIA 才首次拥有“可运行的软件机器”。

### 里程碑 4：整数算术和数据移动

建议逐步增加：

- 寄存器移动；
- 立即数装载；
- `ADD`、`SUB`；
- 按位与/或/异或；
- shift；
- 比较。

同时扩充寄存器数量，不能继续只有一个可分配的 `R0`。

验收标准：

- LLVM IR 中简单整数表达式能生成 XIA 指令；
- SIM 运行后寄存器结果正确；
- 每条指令有边界值测试，例如 0、最大值和溢出；
- 编译器测试检查指令选择，SIM 测试检查执行语义。

### 里程碑 5：内存模型与 load/store

定义并实现：

- 有效地址范围；
- 字节/半字/字 load/store；
- 对齐要求；
- 符号扩展与零扩展；
- 栈所在区域；
- 只读和可写 section；
- 越界与未对齐行为。

验收标准：

- 全局变量和简单局部数据可以读写；
- LLVM 与 SIM 对大小端和对齐理解一致；
- 越界访问得到确定错误；
- ELF section 能装载到规范地址。

### 里程碑 6：控制流

增加：

- 无条件跳转；
- 条件 branch；
- 比较与 branch 的组合规则；
- branch offset 和 relocation；
- `CALL` 与 `RET` 的真实返回地址语义。

验收标准：

- `if/else` 和 `while` 的 LLVM IR 可以运行；
- forward/backward branch 都正确；
- branch 边界距离有编码测试；
- 递归是否支持要明确说明。

### 里程碑 7：ABI、函数调用和栈

这一步必须形成独立的 **XIA ABI 文档**，规定：

- 参数寄存器；
- 返回值寄存器；
- caller-saved 与 callee-saved；
- 返回地址寄存器；
- SP 对齐；
- 栈帧布局；
- 大对象、结构体如何传递；
- 可变参数如何保存和遍历；
- 调试/DWARF 寄存器编号。

LLVM 侧再实现：

- 参数和返回值 lowering；
- call lowering；
- prologue/epilogue；
- frame index elimination；
- register spilling；
- callee-saved 保存恢复。

验收标准：

1. 两个函数可以互相调用；
2. 多参数、返回值、嵌套调用正确；
3. 寄存器压力较大时 spill/reload 正确；
4. 栈在返回后恢复；
5. 可变参数有独立测试。

没有这一阶段，就不应该实现 C 风格 `printf`。

### 里程碑 8：Clang、链接器与最小运行时

范围：

- Clang XIA TargetInfo；
- XIA C 类型模型；
- LLD relocation 支持，或先提供受控的专用链接方案；
- `_start` 启动代码；
- `.text/.rodata/.data/.bss` 初始化；
- `memcpy`、`memset` 等最小运行时；
- `main` 返回后的退出协议。

验收标准：

```c
int main(void) {
  return 42;
}
```

可以从 C 源码经过完整工具链，在 SIM 中结束并向主机返回 42。

### 里程碑 9：先做字符输出，再做 printf

不要直接从完整 `printf` 开始。先选定 SIM 输出通道。

只面向 SIM 时，建议从 **semihosting/hostcall** 开始：

```text
XIA 程序执行 PUTCHAR hostcall
       │
       ▼
SIM 取得一个字符
       │
       ▼
SIM 调用主机输出
```

另一种选择是内存映射调试 UART：

```text
向固定地址 store 一个字节 → SIM 拦截该地址 → 输出字符
```

两者比较：

| 方案 | 优点 | 代价 |
|---|---|---|
| hostcall/semihosting | SIM 实现简单，意图明确，适合个人项目 | ISA 中存在面向宿主的特殊机制 |
| MMIO 调试 UART | 接近裸机设备模型，以后容易替换设备 | 需要定义地址映射和设备访问行为 |
| 共享输出缓冲区 | 适合未来多线程/加速器 kernel | 缓冲区协议、同步和溢出处理更复杂 |

推荐顺序：

1. `putchar`：输出单个字符；
2. `puts`：输出 NUL 结尾字符串；
3. `print_u32` / `print_i32`：验证整数转换；
4. `printf` 最小版：先支持 `%s`、`%c`、`%d`、`%u`、`%x`、`%%`；
5. 宽度、补零等格式；
6. 如果确有需求，再考虑浮点格式。

验收标准：

- `putchar('A')` 在 SIM 主机显示一个 `A`；
- 字符串读取不会越过无效内存；
- 整数最小值、最大值、0 的格式化正确；
- `printf("x=%d\n", 42)` 输出完全匹配；
- 输出缓冲区满时有明确策略；
- 多执行单元场景明确规定输出顺序，或明确声明顺序不保证。

---

## 14. 面向 SIM 的设计建议

因为项目明确不会有 ASIC，可以作出一些对个人开发更友好的选择：

1. **把 SIM 当规范的可执行版本。** 每条 ISA 规则都应在 SIM 中对应到一段容易审查的代码和测试。
2. **先保证正确性和可观察性。** 提供指令 trace、寄存器 dump、内存 dump，比一开始追求速度更重要。
3. **错误要确定。** 非法指令、未对齐、越界、除零都应有固定行为，避免宿主 C++ 的未定义行为泄漏进 XIA 语义。
4. **版本化 ISA。** 编码变化时记录版本，避免编译器和 SIM 悄悄不兼容。
5. **保存 golden tests。** 同一个短程序同时保存预期汇编、预期机器码和预期最终状态。
6. **先单核，再并行。** GPU 风格线程模型会显著增加内存、原子操作和输出设计复杂度。
7. **不要为不存在的 ASIC 保留两套空壳逻辑。** `SIM/ASIC` 可以作为未来扩展概念，但当前唯一真实环境就是 SIM，应优先让这一条路径清晰、完整、可测试。

---

## 15. 日常开发时最安全的循环

每次只增加一个非常小的能力：

```text
修改一项 ISA/ABI 规范
        │
        ▼
修改 XIA .td 或 C++ 后端
        │
        ▼
增量构建 llc
        │
        ▼
检查汇编或机器码
        │
        ▼
运行 LLVM 自动测试
        │
        ▼
在 SIM 中执行并检查最终状态
```

对应命令可以保持简单：

```bash
cmake --build build/xia --target llc -j 2

build/xia/bin/llc \
  -mtriple=xia64-xia-none \
  -filetype=asm \
  /tmp/xia-empty.ll \
  -o -

build/xia/bin/llvm-lit -sv llvm/test/CodeGen/XIA
```

每次提交前至少检查：

```bash
git status --short
git diff --check
git diff --stat
```

`git diff --check` 用来发现多余空白和补丁格式问题；它不替代编译或测试。

---

## 16. 当前阶段的决策建议

如果目标是“拥有一个真正属于自己的后端，并最终在软件模拟器上运行程序和打印”，建议现在作出如下决策：

1. 接受 XIA v0 只是后端骨架，不把它宣传成可执行 ISA；
2. 确认 64 位、大端、ELF 是当前设计起点，仍允许在 ISA v1 冻结前调整具体对齐和 ABI；
3. 下一步优先写 **XIA ISA v1 最小规范**，而不是 `printf`；
4. 第一版 SIM 采用单核顺序执行；
5. 明确程序停止方式，推荐增加 `HALT`，不要让顶层 `RET` 语义含糊；
6. 先做固定编码和最小 SIM，再逐项加入算术、内存、控制流；
7. ABI 完成并通过函数调用测试后，再做 `putchar` 和 `printf`；
8. 因为不会有 ASIC，把 SIM 作为唯一参考实现和验收环境。

这样推进的最终结果不是一个“为了演示而打印 `ret` 的目录”，而是一套可以逐步证明正确性的完整软件机器：

```text
XIA 规范
  ├── LLVM XIA 后端：生成代码
  ├── XIA 汇编/链接工具：形成映像
  ├── XIA SIM：执行代码
  └── XIA 运行时：提供启动、内存和打印
```

当前 v0 已经开始建立第一项；后面的工作应当围绕同一份 ISA/ABI 合同逐层展开。

### 16.1 xrt HostRef 已提供 kernel printf bring-up

在不改变上述 XIA v0 边界的前提下，相邻 `xrt` 现已提供一条可运行的
`host-reference-v1` kernel printf 路径：

1. `xiasimcc` 只把 `__global__`/`__device__` 函数体中的 `printf` 改写为
   `xiaSimDevicePrintf`，host 代码不改写；
2. xrt 在执行每个 launch 时建立有界输出缓冲；
3. 每个 work-item 的格式化结果按 HostRef 串行调度顺序写入缓冲；
4. `cudaDeviceSynchronize` 排空 launch 队列时，runtime 将缓冲刷新到 host stdout；
5. trace 仍明确显示 `engine=host-reference-v1`。

这项能力用于尽早固定用户可见语义和测试，不等价于“XIA 后端已经支持 printf”。
XIA v0 仍然没有 varargs、函数调用、字符串数据、object/image emission 和 ISA
executor，因此本次没有在 `llvm/lib/Target/XIA` 中加入不可执行的伪 printf 指令。
未来真实 XIA 路径应把格式串与类型化参数降低为版本化 device record，再由 executor
和 xrt 实现同样的容量、排序与刷新约定。
