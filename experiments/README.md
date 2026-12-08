# 性能实验与原始数据

在项目根目录用 x86 Linux / WSL2 运行：

```sh
bash experiments/run.sh
```

脚本重新编译并运行三项主要实验，只有在结果校验和测量成功后才会替换本目录的 `results.csv`。若想保留提交的那次测量，可执行 `bash experiments/run.sh --output /tmp/reproduced.csv`。使用 GCC、32 位 C 库（gcc-multilib）、Valgrind/Cachegrind 和 Python 3.10+，无需第三方 Python 包。在提交目录中，把 `experiments/`、`tests/`、`src/` 放在同一级。开发工作目录也可直接运行。

## 实际重跑什么

| 算法 | 输入与版本 | 采集内容 |
|---|---|---|
| rotate | 512×512、544×544；naive_rotate 对比正式 rotate | 内核时间、Cachegrind 计数 |
| smooth | 同上；naive_smooth 对比正式 smooth | 内核时间、Cachegrind 计数，含平均值等辅助计算 |
| deriche | 192×128、720×480 的 float；课程原版对比正式版 | 内核时间、Cachegrind 计数；小数据集另测带完整文本输出的整程序时间 |

旋转和平滑直接链接 `src/perflab/kernels.c`，图像按 64 字节对齐，测试同一组确定性 RGB 输入；逐字节比对原版与优化版的输出。Deriche 使用 `tests/reference/deriche_original.c` 和正式源码，另行比较未舍入的 float 数组。小数据集还通过课程程序入口，核对输出与 `tests/reference/out_base.txt` 完全一致。边界和独立参考算法的完整检查见 `tests/run.sh`。

GCC 使用 `-O2 -g`，Perflab 添加 `-m32`。单核原生计时用 `CLOCK_MONOTONIC_RAW`，各版本交错测试 11 轮。Perflab 每轮预热 2 次、计时 8 次；Deriche 预热 3 次，小/中数据集分别计时 64/8 次。每个样本记录单次调用的平均毫秒数。Cachegrind 使用配置 A（D1 32 KiB、8 路；LL 8 MiB、16 路；行长均为 64 B），每个内核执行一次。Perflab 汇总内核及辅助函数；Deriche 汇总调试信息中内核源码行，排除初始化与打印。原生计时和缓存模拟分开进行。

带输出的计时包含启动、初始化、滤波和把整个数组写入 WSL 临时文件，以进程退出为止，不做 fsync。该组还包含 `optimized_default_stderr` 对照，只在临时构建中停用优化版的输出缓冲，便于区分 I/O 与滤波本身的影响。

## 如何读 results.csv

- `origin=this_run` 是本次实测，`archived` 是从随附 `raw/` 文件整理的历史数据。`source` 指向实验入口或原始记录；带行号的路径可回查文本。已有源码试验、参数扫描及旧采样保存在 `raw/`，默认脚本不重新穷举历史上的 1,056 个分块用例或重新筛选 81 个 Deriche 候选。
- `algorithm/variant` 指明算法与版本，`width/height` 为输入尺寸；`block_side` 仅对正方形块宽扫描有值。比较版本时选相同的 `origin/experiment/algorithm/width/height/scope`。
- `scope=kernel` 只计滤波、旋转或平滑内核；`process_with_dump` 为整程序。`statistic=sample` 是一次时间采样，`sample` 是轮次，`calls_per_sample` 是每轮调用数。`median/p25/p75` 是汇总值，`sample_count` 为原测量轮数。`elapsed_ms` 统一用毫秒；旧 Deriche 表里的微秒已换算。
- `cache_counts` 行保存计数：Ir 为指令数，Dr/Dw 为读写访问数，D1mr/D1mw 为一级数据缓存读写未命中，DLmr/DLmw 为末级读写未命中。`D1_misses=D1mr+D1mw`，`D1_miss_pct=100×D1_misses/(Dr+Dw)`。旧文件未记录的指标留空；零表示实际测到零。
- 历史 Deriche 名称、分组宽度和测量阶段见 `raw/deriche-whole/results.txt`。只有汇总值的旧实验保留为汇总行。不同机器和负载下的原生耗时会变化。
