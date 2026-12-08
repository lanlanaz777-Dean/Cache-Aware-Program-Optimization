# 正确性与边界测试

在 x86 Ubuntu 或 WSL2 的项目根目录运行：

```sh
bash tests/run.sh
```

依赖 Python 3、Make、GCC 和课程 Makefile 使用的 32 位编译环境（Ubuntu 的 gcc-multilib）。所有程序都从源码编译到临时目录。若课程驱动的计时补偿导致每像素周期数非正，脚本会使用原始周期计数重跑同一套驱动检查，并打印提示。测试失败会输出原因并返回非零状态。

- **rotate、smooth**：先运行课程 `driver -t`，再直接调用正式的 `rotate()`、`smooth()`。18 个尺寸覆盖 1、2、3，16 和 32 的分块边界，课程驱动的标准尺寸，以及 512、544、1024。分别使用确定性混合 RGB 和全 65535 的图像。旋转使用逆坐标映射，平滑使用逐个有效邻居求和的独立参考算法。每个像素的三个分量都必须完全一致，同时检查源图是否被改写。
- **Deriche**：先用正式程序的 SMALL 配置与 `reference/out_base.txt` 做字节比较。再测试 10 组尺寸和精度，包括单行、单列、恰好一块、两方向都有尾块、197×131 的 double 和 720×480 的 float。对照源 `reference/deriche_original.c` 取自课程提供的 PolyBench 4.2.1-beta 原始压缩包。比较时两个程序都输出全精度十六进制浮点数。每个元素都须为有限数且满足 `math.isclose`：float 的绝对/相对容差为 `1e-6/1e-5`，double 为 `1e-12/1e-10`。

GitHub 仓库的源码位于 `src/perflab/` 和 `src/polybench/polybench-c-4.2.1-beta/`。测试脚本也支持将 PolyBench 的 `medley/` 和 `utilities/` 直接放在 `src/polybench/` 下，以及课程原始开发目录。
