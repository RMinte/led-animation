# RM‑01 灯板自动灯效部署手册

从运行中的 RM‑01 读回并核对，采集时间 **2026-11-28 22:08:13（设备本地时间）**。固件 **0.6.5+ab7d8bee4d.352da26c**，矩阵 **32×32 / 1,024 颗 LED**。自动化配置保存在 TF 卡。记录时自动灯效已开启，当前是蓝色呼吸，矩阵亮度为 74。

这份 MD 可以单独转给另一个 AI。末尾的 **原样配置 JSON** 是创建对象用的实际参数，**GIF 压缩包**包含已上板的 9 个 GIF。部署用 TianshanOS 自带的 SSH 指令、REST／Socket.IO 数据源、规则和 LED CLI。

## 1. 先对好机器和路径

| 项目 | 这台设备的值 |
|---|---|
| TianshanOS 管理端 | `http://10.10.99.97` |
| 98 的 SSH 主机 | `rm01@10.10.99.98:22`，保存的主机 ID 是 `rm01@10.10.99.98` |
| vLLM | 98 上的 `58000` 端口，模型 API 名称 `RM-01 VLM` |
| 温度遥测 | `http://10.10.99.98:58090` 的 Socket.IO `tegrastats_update` 事件 |
| 板上 GIF 目录 | `/sdcard/animation` |
| 自动／手动模式 | `/sdcard/animation/.led-mode` 下面的唯一子目录 `on` 或 `manual` |

换电脑或设备时，按实际地址替换管理端、SSH 主机和 Socket.IO URL。SSH 指令里的 `127.0.0.1:58000` 是 **98 自己访问自己的 vLLM**。四个灯效本地 REST 源和模式源里的 `127.0.0.1/api/v1/…` 是 **RM‑01 自己访问自己的 API**。两处应各自保留环回地址。矩阵设备名为 `matrix`。

TianshanOS 管理端用目标设备管理员登录。SSH 主机选已经能连通、已确认主机身份的配置。换机器时把 JSON 里三张 SSH 指令的 `host_id` 一起换成实际主机 ID。登录密码、访问令牌与 SSH 私钥由目标环境提供。

## 2. 状态和图片对应关系

每张 GIF 都在 `/sdcard/animation/`。蓝色呼吸保留为默认在线待机，按实际信号切换下列状态。

| 状态 | 规则或信号 | 图片 |
|---|---|---|
| 日间空闲 | `led-vllm-idle`，`@idle`，日间 | `02_radial_breathe_32x32.gif` |
| 夜间空闲 | `led-vm-night-idle`，`@idle`，设备本地 **23:00 到次日 07:00** | `08_glider_life_32x32.gif` |
| 忙碌 | `led-vm-busy`，运行数与排队数之和大于零，这轮未观察到 token 计数增加 | `04_halo_pendulum_32x32.gif` |
| 持续出 token | `led-vm-flow`，服务忙，且同一引擎的输出 token 计数较前一次增加 | `07_ribbon_loop_32x32.gif` |
| 一轮正常完成 | `led-vm-done`，同一引擎的 `stop` 计数增加，当前运行和排队均已清空 | `06_done_32x32.gif` |
| 模型启动中 | `led-vm-loading`，发现 58000 对应的 vLLM 进程，服务尚未就绪 | `05_inward_spiral_32x32.gif` |
| 模型启动完成 | `led-vm-ready`，新实例的指标可读，且此前处于加载／停止状态，或引擎创建时间发生变化 | `05_deploying_32x32.gif` |
| 高温 | `led-vm-hot`，有效 `tj` 达 **70°C** 切入，降到 **68°C** 解除 | `01_ember_sparks_32x32.gif` |
| 98 的数据掉线或无效 | `led-vm-tj-offline`、`led-vm-metrics-offline`、`led-vm-empty`。变量连续约 **10 秒**无新数据会标为过期，空的解析结果按无效处理 | `06_heartbeat_ecg_32x32.gif` |
| 模型停掉且没有新的启动进程 | `led-vm-off`，采样返回 `@off` | 执行 `led --clear --device matrix` |

优先级是**有效的高温信号优先**，其次是数据掉线或无效，然后才选模型状态。高温判断使用 `agx_info.temperature.tj` 及其过期标记。待机使用设备本地时区，日夜规则读取 `time.info` 的同步状态。

火箭和对勾在 `led --image` 执行成功后开始计算实际播放时间。回待机前，火箭至少留 **2,700 ms**，对勾至少留 **3,200 ms**。它们在等待期间收到 `@idle` 也会继续播放，随后由规则在下一次有效评估时切回日间或夜间待机。实测设备端分别约 **5.0 秒**和 **4.7 秒**。固件的 GIF 播放器循环播放，实际停留会受采样和规则评估时机影响。流光依据 vLLM 汇总 token 计数，因此涵盖模型生成的 token。

## 3. 三张 SSH 指令卡怎么建

在 TianshanOS 打开 **指令 → 选择 98 → 新建指令**。以下内容逐项填写并保存。指令 ID 是引用键，规则用 ID 调用它。SSH 密钥和登录凭据由已经保存的主机提供。

### Qwen3.8-27B-NVFP4

这台 98 原有的模型启动卡。目标 98 需要已有 ~/miniconda3、Conda 环境 vllm0210、CUDA 路径和本机模型目录。已有同一服务时沿用既有启动方式。启动期间灯板按进程和可用指标判断螺旋、火箭。

ID `Qwen3_8-27B-NVFP4`，主机 `rm01@10.10.99.98`，图标 `ri-rocket-line`。

启用。后台运行 开启，服务模式 开启，执行超时 30 秒，命中即停止 关闭。

变量名前缀 `Qwen3.8-27B-NVFP4`，输出提取 留空。

期望匹配 留空，失败匹配 留空。

就绪匹配 `Application startup complete`，就绪检测超时 430 秒，检查间隔 3000 ms。

```sh
bash -c 'source ~/miniconda3/etc/profile.d/conda.sh && conda activate vllm0210 && export CUDA_HOME=/usr/local/cuda TRITON_PTXAS_PATH=/usr/local/cuda/bin/ptxas TRITON_PTXAS_BLACKWELL_PATH=/usr/local/cuda/bin/ptxas MAX_JOBS=2 && export PATH=/usr/local/cuda/bin:$PATH && vllm serve "/home/rm01/models/dev/llm/Qwen3.8-27B-NVFP4/" --host 0.0.0.0 --port 58000 --gpu-memory-utilization 0.4 --max-model-len auto --served-model-name "RM-01 VLM" --enable-prefix-caching --enable-chunked-prefill --enable-auto-tool-choice --tool-call-parser qwen3_coder --reasoning-parser qwen3 --tensor-parallel-size 1 --default-chat-template-kwargs "{\"enable_thinking\": false}" --attention-backend FLASHINFER --max-num-seqs 4 --max-num-batched-tokens 2048 --speculative-config "{\"method\":\"mtp\",\"num_speculative_tokens\":3}"'
```

### vLLM 空闲检测

手动诊断卡。读取运行与排队数并返回 idle 或 busy，结果在 vllm_idle.extracted。验证过的首张空闲检测卡。

ID `vllm-idle`，主机 `rm01@10.10.99.98`，图标 `ri-pulse-line`。

启用。后台运行 关闭，服务模式 关闭，执行超时 8 秒，命中即停止 关闭。

变量名前缀 `vllm_idle`，输出提取 `vllm_state=(.*)`。

期望匹配 留空，失败匹配 留空。

描述字段填入「读取 98 上 vLLM 的运行数和排队数，返回 idle 或 busy。」。

```sh
metrics=$(curl --noproxy '*' -fsS --max-time 3 http://127.0.0.1:58000/metrics) || exit $?
printf '%s\n' "$metrics" | awk '/^vllm:num_requests_running[{ ]/ { running += $NF; have_running = 1 } /^vllm:num_requests_waiting[{ ]/ { waiting += $NF; have_waiting = 1 } END { if (!have_running || !have_waiting) { print "vLLM metrics missing" > "/dev/stderr"; exit 1 } printf "vllm_state=%s\n", (running + waiting == 0 ? "idle" : "busy") }'
```

### vLLM 灯效状态采样

自动采样卡，由 led-vm-poll 约每 2.4 秒调用，输出写入 led_vm_poll.extracted。字段依次是引擎创建时间、累计输出 token、累计 stop 数和状态。自动化运行时把上次采样带入命令。命令行有结果提取时同一个采样过程与 LED 规则保持独立。

ID `led-vllm-sample`，主机 `rm01@10.10.99.98`，图标 `ri-pulse-line`。

启用。后台运行 关闭，服务模式 关闭，执行超时 2 秒，命中即停止 关闭。

变量名前缀 `led_vm_poll`，输出提取 `sample=(.*);`。

期望匹配 留空，失败匹配 留空。

描述字段填入「只读采集忙闲、生成计数、完成信号和加载日志。」。

```sh
m=$(curl --noproxy '*' -fsS -m 1 http://127.0.0.1:58000/metrics 2>/dev/null) || {
p=$(pgrep -n -f '[v]llm serve .*--port[ =]58000([ ]|$)');f=/proc/$p/fd/1;s=off
if [ -n "$p" ] && { [ ! -f "$f" ] || ! grep -F "(APIServer pid=$p)" "$f" | grep -Fq 'Application startup complete'; }; then s=load; fi
printf 'sample=0 0 0 @%s;\n' "$s"; exit; }
printf '%s\n' "$m" | awk -v p='${ledvm.sample}' '
/^vllm:num_requests_(running|waiting)[{ ]/{b+=$NF;n++}
/^vllm:generation_tokens_total[{ ]/{t+=$NF;g++}
/^vllm:request_success_total\{.*finished_reason="stop"/{d+=$NF;f++}
/^vllm:request_success_created\{.*finished_reason="stop"/{if($NF>e)e=int($NF)}
END{if(n<2||!g||!f||!e)exit 1;split(p,a);x=b?(e==a[1]&&t>a[2]?"flow":"busy"):"idle";if(a[4]=="@load"||a[4]=="@off"||(a[1]>0&&e!=a[1]))x="ready";else if(!b&&e==a[1]&&d>a[3])x="done";printf "sample=%.0f %.0f %.0f @%s;\n",e,t,d,x}'
```

## 4. LED 指令怎么接到规则

LED 指令在 **自动化 → 规则**中的 **CLI 指令**步骤里，由 RM‑01 本机执行。以空闲蓝色呼吸为例，CLI 完整内容为：

```sh
led --image --device matrix --file /sdcard/animation/02_radial_breathe_32x32.gif
```

播放规则按顺序把 `ledvm.io.status` 写为 `pending`、执行 CLI（结果变量名前缀 `ledvm.io`），CLI 确认 `success` 后再记当前画面 `ledvm.active`。同一画面已经在播时，规则通过 `ledvm.active != 目标画面` 阻止重复从头播放。火箭和对勾成功后还分别写入 `ledvm.notice=ready` 与 `ledvm.notice=done`。

### 4.1 自动和手动开关

系统首页有两张现有规则入口，来自 `led-vm-pause` 和 `led-vm-restore`。它们通过重命名 TF 卡上的**目录**持久化模式。

```sh
# 暂停自动时执行，之后让矩阵停在手动可控状态
mv /sdcard/animation/.led-mode/on /sdcard/animation/.led-mode/manual
led --stop-effect --device matrix

# 从手动恢复时执行，自动规则会重新选择当前该显示的画面
mv /sdcard/animation/.led-mode/manual /sdcard/animation/.led-mode/on
```

暂停先检查 `ledvm.control=on`；成功写入模式后再停止当前动画并清空画面记录。恢复时允许在已经是 `on` 的状态下清空画面记录一次，让自动规则重新选择。目录 `.led-mode` 应只有一个状态子目录。模式数据源每 1 秒读它的第一个条目，更新 `ledvm.control`。手动模式期间 SSH 采样照常，自动播放规则只在 `on` 时接管矩阵。

### 4.2 规则清单

下表按设备当前的规则顺序列出。比较运算、步骤条件、写入变量和触发方式用附录 JSON 中的完整定义。页面编辑器和固件支持的内联动作可能显示不同，复现时直接用原生 API 写入 JSON 定义。

| ID | 用途 | 执行指令或动作 | 冷却 / 当前状态 |
|---|---|---|---|
| `led-vllm-idle-stop` | vLLM 忙碌时停止蓝色呼吸 | `led --clear --device matrix` → `led_vllm_idle.status="pending"` | 2000 ms / 停用 |
| `led-vllm-idle` | vLLM 空闲时播放蓝色呼吸 | `ledvm.io.status="pending"` → `led --image --device matrix --file /sdcard/animation/02_radial_breathe_32x32.gif` → `ledvm.active="idle"` | 1000 ms / 启用 |
| `led-vm-poll` | 灯板轮询 vLLM 状态 | 运行 SSH 指令 `led-vllm-sample` | 2400 ms / 启用 |
| `led-vm-night` | 灯效进入夜间 | `ledvm.night=true` | 3000 ms / 启用 |
| `led-vm-day` | 灯效恢复日间 | `ledvm.night=false` | 3000 ms / 启用 |
| `led-vm-hot-set` | 灯效高温进入 | `ledvm.hot=true` | 500 ms / 启用 |
| `led-vm-hot-clear` | 灯效高温解除 | `ledvm.hot=false` | 500 ms / 启用 |
| `led-vm-hot` | 灯板：高温火花 | `ledvm.io.status="pending"` → `led --image --device matrix --file /sdcard/animation/01_ember_sparks_32x32.gif` → `ledvm.active="hot"` | 1000 ms / 启用 |
| `led-vm-tj-offline` | 灯板：98 温度数据掉线 | `ledvm.io.status="pending"` → `led --image --device matrix --file /sdcard/animation/06_heartbeat_ecg_32x32.gif` → `ledvm.active="offline"` | 1000 ms / 启用 |
| `led-vm-metrics-offline` | 灯板：98 推理状态掉线 | `ledvm.io.status="pending"` → `led --image --device matrix --file /sdcard/animation/06_heartbeat_ecg_32x32.gif` → `ledvm.active="offline"` | 1000 ms / 启用 |
| `led-vm-empty` | 灯板：推理状态无效 | `ledvm.io.status="pending"` → `led --image --device matrix --file /sdcard/animation/06_heartbeat_ecg_32x32.gif` → `ledvm.active="offline"` | 1000 ms / 启用 |
| `led-vm-loading` | 灯板：模型加载螺旋 | `ledvm.io.status="pending"` → `led --image --device matrix --file /sdcard/animation/05_inward_spiral_32x32.gif` → `ledvm.active="load"` | 1000 ms / 启用 |
| `led-vm-ready` | 灯板：启动完成火箭 | `ledvm.io.status="pending"` → `led --image --device matrix --file /sdcard/animation/05_deploying_32x32.gif` → `ledvm.active="ready"` → `ledvm.notice="ready"` | 1000 ms / 启用 |
| `led-vm-done` | 灯板：正常完成对勾 | `ledvm.io.status="pending"` → `led --image --device matrix --file /sdcard/animation/06_done_32x32.gif` → `ledvm.active="done"` → `ledvm.notice="done"` | 1000 ms / 启用 |
| `led-vm-flow` | 灯板：输出 token 流光 | `ledvm.io.status="pending"` → `led --image --device matrix --file /sdcard/animation/07_ribbon_loop_32x32.gif` → `ledvm.active="flow"` | 1000 ms / 启用 |
| `led-vm-busy` | 灯板：推理忙碌双弧 | `ledvm.io.status="pending"` → `led --image --device matrix --file /sdcard/animation/04_halo_pendulum_32x32.gif` → `ledvm.active="busy"` | 1000 ms / 启用 |
| `led-vm-night-idle` | 灯板：夜间空闲游走 | `ledvm.io.status="pending"` → `led --image --device matrix --file /sdcard/animation/08_glider_life_32x32.gif` → `ledvm.active="night"` | 1000 ms / 启用 |
| `led-vm-off` | 灯板：模型未运行时清屏 | `ledvm.io.status="pending"` → `led --clear --device matrix` → `ledvm.active="off"` | 1000 ms / 启用 |
| `led-vm-ready-idle` | 灯板：ready 提示结束后恢复待机 | `ledvm.io.status="pending"` → `led --image --device matrix --file /sdcard/animation/02_radial_breathe_32x32.gif` → `ledvm.active="idle"` | 1000 ms / 启用 |
| `led-vm-ready-night` | 灯板：ready 提示结束后恢复待机 | `ledvm.io.status="pending"` → `led --image --device matrix --file /sdcard/animation/08_glider_life_32x32.gif` → `ledvm.active="night"` | 1000 ms / 启用 |
| `led-vm-done-idle` | 灯板：done 提示结束后恢复待机 | `ledvm.io.status="pending"` → `led --image --device matrix --file /sdcard/animation/02_radial_breathe_32x32.gif` → `ledvm.active="idle"` | 1000 ms / 启用 |
| `led-vm-done-night` | 灯板：done 提示结束后恢复待机 | `ledvm.io.status="pending"` → `led --image --device matrix --file /sdcard/animation/08_glider_life_32x32.gif` → `ledvm.active="night"` | 1000 ms / 启用 |
| `led-vm-restore` | 恢复自动灯效 | `ledvm.mode_write.status="pending"` → `ledvm.active=""` → `mv /sdcard/animation/.led-mode/manual /sdcard/animation/.led-mode/on` → `ledvm.active=""` → `ledvm.control="on"` | 0 ms / 手动 |
| `led-vm-pause` | 暂停自动灯效 | `ledvm.mode_write.status="pending"` → `mv /sdcard/animation/.led-mode/on /sdcard/animation/.led-mode/manual` → `ledvm.control="manual"` → `led --stop-effect --device matrix` → `ledvm.active=""` | 0 ms / 手动 |
| `led-vm-notice-ready-end` | 火箭完整播放后允许回待机 | `ledvm.notice=""` | 0 ms / 启用 |
| `led-vm-notice-done-end` | 对勾停留后允许回待机 | `ledvm.notice=""` | 0 ms / 启用 |
| `led-vm-notice-cancel` | 灯效切到其它状态时释放提示 | `ledvm.notice=""` | 0 ms / 启用 |

## 5. 数据源、变量和创建顺序

### 5.1 数据源

> 先复用已经为 TTO 或系统监控服务的 `agx_info`。如果目标机已有同名数据源，应先核对它的 URL、事件名和自动发现设置，否则可能影响正在使用的温度变量。

| ID | 输入与间隔 | 映射 |
|---|---|---|
| `agx_info` | `http://10.10.99.98:58090`，事件 `tegrastats_update`，重连 5000 ms | 自动发现，温度原始变量 `agx_info.temperature.tj` |
| `led-vm-temperature` | `http://127.0.0.1/api/v1/automation/variables/list?prefix=agx_info.temperature.tj`，500 ms | `variables[0].value` → `ledvm.tj`；`variables[0].stale` → `ledvm.tj_stale` |
| `led-vm-sample` | `http://127.0.0.1/api/v1/automation/variables/list?prefix=led_vm_poll.extracted`，400 ms | `variables[0].value` → `ledvm.sample`；`variables[0].stale` → `ledvm.sample_stale`；`variables[0].age_ms` → `ledvm.sample_age` |
| `led-vm-clock` | `http://127.0.0.1/api/v1/time/info`，2000 ms | `datetime` → `ledvm.clock`；`synced` → `ledvm.clock_synced` |
| `led-vm-mode` | `http://127.0.0.1/api/v1/storage/list?path=/sdcard/animation/.led-mode`，1000 ms | `entries[0].name` → `ledvm.control` |
| `led-vm-playback-age` | `http://127.0.0.1/api/v1/automation/variables/list?prefix=ledvm.active`，250 ms | `variables[0].value` → `ledvm.play_scene`；`variables[0].age_ms` → `ledvm.play_ms` |

设备上的 8 个已保存变量的初始值如下。SSH 指令的 `.extracted`、`.status` 等结果变量由指令配置注册。REST 源成功获取字段后会填充映射目标，附录只保存用户定义的初始值。

| 变量 | 初始值 |
|---|---|
| `led_vllm_idle.status` | `"pending"` |
| `ledvm.control` | `"setup"` |
| `ledvm.active` | `""` |
| `ledvm.io.status` | `"pending"` |
| `ledvm.hot` | `false` |
| `ledvm.night` | `false` |
| `ledvm.mode_write.status` | `"pending"` |
| `ledvm.notice` | `""` |

### 5.2 按此顺序部署

1. **登录及预检。** 在管理端登录，后续请求使用 `Authorization: Bearer <token>`。读取 `GET /api/v1/automation/config/status`，确认自动化启用、TF 卡可用，并核对配置源。读 `GET /api/v1/led/list`，确认存在 `matrix`。确认目标 98 的 `GET /health` 和 `GET /metrics` 可用。对已有配置先列出并比对 ID，再处理同名记录。
2. **上传素材。** 解开本 MD 内置 ZIP，将 `animation/` 中的 9 个 GIF 上传到 `/sdcard/animation/`。网页「文件」可上传，API 是 `POST /api/v1/file/upload?path=<URL 编码后的完整路径>`，请求体为 GIF 文件原始字节。用 `GET /api/v1/file/download?path=…` 下载并与 SHA‑256 对照。
3. **建变量。** 用附录 `variables` 的每个对象调用 `POST /api/v1/automation/variables/set`。新部署以 `ledvm.control=setup` 暂停轮询和灯板接管。已有设备的实时模式如果由 TF 卡目录驱动，按原模式处理。
4. **建指令。** 用附录 `ssh_commands` 调 `POST /api/v1/ssh/commands/add`。模型启动卡需要目标 98 具有第 3 节列出的软件环境；已有等价服务时可复用既有启动卡。灯效轮询规则引用的指令 ID 固定是 `led-vllm-sample`。
5. **建数据源。** 用 `POST /api/v1/automation/sources/add` 建 `sources`。模式数据源 `led-vm-mode` 留到规则全部建好后创建。其他本地 REST 源的 URL 和 JSON 映射照附录。
6. **建规则。** 按附录 `rules` 的顺序用 `POST /api/v1/automation/rules/add`。`led-vllm-idle-stop` 是首轮手动测试留下的停用记录，原样复制时保持 `enabled=false`。现行清屏由 `led-vm-off` 负责。目标机若已有相同 ID 的旧灯效版本，核对定义后用 `POST /api/v1/automation/rules/update` 更新那一条。
7. **启用自动灯效。** 确认 `/sdcard/animation/.led-mode` 中只存在一个模式子目录。全新部署可用 `POST /api/v1/storage/mkdir`，先创建 `/sdcard/animation/.led-mode`，再创建 `/sdcard/animation/.led-mode/on`，请求体字段均为 `path`，随后创建模式源；也可以在 TF 卡上创建同名空目录。若已有 `manual`，优先用系统首页 **恢复自动灯效**，保留单一目录。状态应读到 `ledvm.control=on`。
8. **验收。** 用 `GET /api/v1/automation/variables/list?prefix=ledvm.` 看实时变量，`GET /api/v1/automation/rules/list` 看启用、运行和触发次数。`ledvm.sample` 应随 98 的响应更新，`ledvm.tj_stale` 和 `ledvm.sample_stale` 在健康时为 `false`。空闲时确认 `ledvm.active=idle`（夜间为 `night`），且 `ledvm.io.status=success`。下一步发一条短请求看流光／对勾／待机。用户手动验证模型启停时看启动螺旋和就绪火箭。

**每个配置写入接口**都要在对象参数里加最新的 `active_version`。在当前设备用 `GET /api/v1/automation/config/status` 获取。写入后以 JSON 的 `code=0` 和 `data.saved=true` 确认保存。版本冲突就重新读取并比对新配置。设备当前完整配置中还有其他自动化，逐项应用本手册对象即可。

### 5.3 快速排查

| 现象 | 优先检查 |
|---|---|
| 用户手动点「空闲检测」成功，自动灯效没有切换 | 手动卡更新 `vllm_idle.extracted`；自动链读 `led_vm_poll.extracted → ledvm.sample`。先查 `led-vm-poll`、`ledvm.control` 和模式目录。 |
| 持续播放心电图 | 看 `ledvm.tj_stale`、`ledvm.sample_stale` 和 `ledvm.sample`。分别检查 98 的 Socket.IO 和 SSH/vLLM 指标。读数都恢复后自动重新挑选画面。 |
| 启动时迟迟没有螺旋 | 检查 SSH 主机是否看到含 `vllm serve` 和 `--port 58000` 的前端进程；当前规则从发现进程且 API 尚未就绪开始判断。 |
| 模型正常结束却没对勾 | 确认该实例的 `vllm:request_success_total` 中 `finished_reason="stop"` 计数增加，而且采样时运行及排队已经清空。 |
| 火箭或对勾仍然太快 | 检查 `ledvm.notice`、`ledvm.play_scene`、`ledvm.play_ms`；待机规则应等 `ledvm.notice` 释放。 |
| CLI 报成功，现场却没有看到 | 对照 `ledvm.active` 和命令时间，让现场人员看矩阵。设备的成功返回只确认播放指令执行成功。 |
| 自动模式启用不了 | `.led-mode` 应只有一个名为 `on` 或 `manual` 的目录。检查 `ledvm.mode_write.status` 和 TF 卡是否可写。 |

本机已验证日间待机、流光、正常结束对勾、加载螺旋与就绪火箭。高温、10 秒掉线和夜间触发仍应由目标设备按实际情况验收。火箭的延长时长用原就绪规则试播验证过，试播期间模型服务持续运行。

## 6. 给部署 AI 的提取办法

把这份 MD 放在部署电脑上。可先运行下面的 Python，在当前目录提取配置和 9 个 GIF。脚本在部署电脑运行，RM‑01 从现有 API 接收配置。

```python
import base64
import hashlib
import io
import json
import re
import sys
import zipfile
from pathlib import Path

md = Path(sys.argv[1]).read_text(encoding="utf-8")

def block(marker):
    pattern = r"<!-- BEGIN " + marker + r" -->\n" + chr(96) * 3
    pattern += r"[^\n]*\n(.*?)\n" + chr(96) * 3 + r"\n<!-- END " + marker + r" -->"
    match = re.search(pattern, md, re.S)
    if not match:
        raise ValueError("缺少数据块 " + marker)
    return match.group(1)

config = json.loads(block("RM01_NATIVE_CONFIG"))
archive = base64.b64decode("".join(block("RM01_GIF_ZIP_BASE64").split()), validate=True)
assert hashlib.sha256(archive).hexdigest() == config["gif_zip_sha256"]
root = Path("rm01-led-deploy")
root.mkdir()
with zipfile.ZipFile(io.BytesIO(archive)) as bundle:
    expected = {item["path"].removeprefix("/sdcard/"): item for item in config["files"]}
    assert sorted(bundle.namelist()) == sorted(expected)
    for relative, item in expected.items():
        payload = bundle.read(relative)
        assert hashlib.sha256(payload).hexdigest() == item["sha256"], relative
        dest = root / relative
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(payload)
(root / "native-config.json").write_text(
    json.dumps(config, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
)
print(root.resolve())
```

例如把上面的代码存为 `extract.py`，执行 `python3 extract.py TianshanOS-RM01-灯效部署手册.md`。提取出的 `native-config.json` 和 `animation/` 就是部署输入。压缩包可以直接解出这 9 张 GIF，不需要从别处下载。

## 附录 A　设备原样配置

每个数组元素是对应创建接口的对象参数。`files`、`gif_zip_sha256` 和 `reference` 用于校验或说明目标设备。JSON 中命令的换行写为 `\n`，解析后按原样提交。

<!-- BEGIN RM01_NATIVE_CONFIG -->
```json
{
  "reference": {
    "bmc_base_url": "http://10.10.99.97",
    "ssh_host_id": "rm01@10.10.99.98",
    "firmware": "0.6.5+ab7d8bee4d.352da26c",
    "matrix": "matrix",
    "animation_root": "/sdcard/animation",
    "mode_parent": "/sdcard/animation/.led-mode",
    "mode_start_directory": "/sdcard/animation/.led-mode/on"
  },
  "gif_zip_sha256": "92d9efee3865bea6c8ac368c65fae8ef417b51f60b73f908dfb8a27accc74622",
  "files": [
    {
      "path": "/sdcard/animation/01_ember_sparks_32x32.gif",
      "sha256": "35cfa3521ac850ff13f56e50f213c37631f9b8288eb7a84ad84c3ffec1c99fd3",
      "bytes": 9469,
      "width": 32,
      "height": 32
    },
    {
      "path": "/sdcard/animation/02_radial_breathe_32x32.gif",
      "sha256": "3bf10d81684bc2768a32f433ea3a2d0712555dfada28e4622b53ca43ef444c74",
      "bytes": 5529,
      "width": 32,
      "height": 32
    },
    {
      "path": "/sdcard/animation/04_halo_pendulum_32x32.gif",
      "sha256": "b2ae5865c33c34f6a30a7fb1507ae3de11244a4e7703c636f5e8e4ee61274c74",
      "bytes": 7883,
      "width": 32,
      "height": 32
    },
    {
      "path": "/sdcard/animation/05_deploying_32x32.gif",
      "sha256": "8a049c78807ccebeb933624be66601ac8b1a843f6f979c53707668817a93b200",
      "bytes": 2853,
      "width": 32,
      "height": 32
    },
    {
      "path": "/sdcard/animation/05_inward_spiral_32x32.gif",
      "sha256": "16ae3c651a69c4dc2dfefd1aa05e44ea8bd317f7397bc6b7cabdfa26ad77f410",
      "bytes": 6928,
      "width": 32,
      "height": 32
    },
    {
      "path": "/sdcard/animation/06_done_32x32.gif",
      "sha256": "0642b1de5be6bcc4408508609e86a8c4504d023104d664fa98b36f2295e94dfd",
      "bytes": 3407,
      "width": 32,
      "height": 32
    },
    {
      "path": "/sdcard/animation/06_heartbeat_ecg_32x32.gif",
      "sha256": "134e15c3920a31fd65af377865bbc7dfb3997246b27096247594501083715973",
      "bytes": 6063,
      "width": 32,
      "height": 32
    },
    {
      "path": "/sdcard/animation/07_ribbon_loop_32x32.gif",
      "sha256": "980de0fa201f0b301158368748c0a73d4526965991881c09c70fd36fb5e471db",
      "bytes": 8199,
      "width": 32,
      "height": 32
    },
    {
      "path": "/sdcard/animation/08_glider_life_32x32.gif",
      "sha256": "e04e9cf4cb2c70b51e22961225cd737e316943a6c28a236805d5c4f4f9196ca9",
      "bytes": 3948,
      "width": 32,
      "height": 32
    }
  ],
  "variables": [
    {
      "name": "led_vllm_idle.status",
      "value": "pending",
      "value_type": 4,
      "source_id": "user",
      "persistent": false
    },
    {
      "name": "ledvm.control",
      "value": "setup",
      "value_type": 4,
      "source_id": "user",
      "persistent": false
    },
    {
      "name": "ledvm.active",
      "value": "",
      "value_type": 4,
      "source_id": "user",
      "persistent": false
    },
    {
      "name": "ledvm.io.status",
      "value": "pending",
      "value_type": 4,
      "source_id": "user",
      "persistent": false
    },
    {
      "name": "ledvm.hot",
      "value": false,
      "value_type": 1,
      "source_id": "user",
      "persistent": false
    },
    {
      "name": "ledvm.night",
      "value": false,
      "value_type": 1,
      "source_id": "user",
      "persistent": false
    },
    {
      "name": "ledvm.mode_write.status",
      "value": "pending",
      "value_type": 4,
      "source_id": "user",
      "persistent": false
    },
    {
      "name": "ledvm.notice",
      "value": "",
      "value_type": 4,
      "source_id": "user",
      "persistent": false
    }
  ],
  "ssh_commands": [
    {
      "id": "Qwen3_8-27B-NVFP4",
      "host_id": "rm01@10.10.99.98",
      "name": "Qwen3.8-27B-NVFP4",
      "icon": "ri-rocket-line",
      "enabled": true,
      "nohup": true,
      "varName": "Qwen3.8-27B-NVFP4",
      "timeout": 30,
      "stopOnMatch": false,
      "serviceMode": true,
      "readyPattern": "Application startup complete",
      "readyTimeout": 430,
      "readyInterval": 3000,
      "command": "bash -c 'source ~/miniconda3/etc/profile.d/conda.sh && conda activate vllm0210 && export CUDA_HOME=/usr/local/cuda TRITON_PTXAS_PATH=/usr/local/cuda/bin/ptxas TRITON_PTXAS_BLACKWELL_PATH=/usr/local/cuda/bin/ptxas MAX_JOBS=2 && export PATH=/usr/local/cuda/bin:$PATH && vllm serve \"/home/rm01/models/dev/llm/Qwen3.8-27B-NVFP4/\" --host 0.0.0.0 --port 58000 --gpu-memory-utilization 0.4 --max-model-len auto --served-model-name \"RM-01 VLM\" --enable-prefix-caching --enable-chunked-prefill --enable-auto-tool-choice --tool-call-parser qwen3_coder --reasoning-parser qwen3 --tensor-parallel-size 1 --default-chat-template-kwargs \"{\\\"enable_thinking\\\": false}\" --attention-backend FLASHINFER --max-num-seqs 4 --max-num-batched-tokens 2048 --speculative-config \"{\\\"method\\\":\\\"mtp\\\",\\\"num_speculative_tokens\\\":3}\"'"
    },
    {
      "id": "vllm-idle",
      "host_id": "rm01@10.10.99.98",
      "name": "vLLM 空闲检测",
      "desc": "读取 98 上 vLLM 的运行数和排队数，返回 idle 或 busy。",
      "icon": "ri-pulse-line",
      "enabled": true,
      "nohup": false,
      "extractPattern": "vllm_state=(.*)",
      "varName": "vllm_idle",
      "timeout": 8,
      "stopOnMatch": false,
      "serviceMode": false,
      "command": "metrics=$(curl --noproxy '*' -fsS --max-time 3 http://127.0.0.1:58000/metrics) || exit $?\nprintf '%s\\n' \"$metrics\" | awk '/^vllm:num_requests_running[{ ]/ { running += $NF; have_running = 1 } /^vllm:num_requests_waiting[{ ]/ { waiting += $NF; have_waiting = 1 } END { if (!have_running || !have_waiting) { print \"vLLM metrics missing\" > \"/dev/stderr\"; exit 1 } printf \"vllm_state=%s\\n\", (running + waiting == 0 ? \"idle\" : \"busy\") }'"
    },
    {
      "id": "led-vllm-sample",
      "host_id": "rm01@10.10.99.98",
      "name": "vLLM 灯效状态采样",
      "desc": "只读采集忙闲、生成计数、完成信号和加载日志。",
      "icon": "ri-pulse-line",
      "enabled": true,
      "nohup": false,
      "extractPattern": "sample=(.*);",
      "varName": "led_vm_poll",
      "timeout": 2,
      "stopOnMatch": false,
      "serviceMode": false,
      "command": "m=$(curl --noproxy '*' -fsS -m 1 http://127.0.0.1:58000/metrics 2>/dev/null) || {\np=$(pgrep -n -f '[v]llm serve .*--port[ =]58000([ ]|$)');f=/proc/$p/fd/1;s=off\nif [ -n \"$p\" ] && { [ ! -f \"$f\" ] || ! grep -F \"(APIServer pid=$p)\" \"$f\" | grep -Fq 'Application startup complete'; }; then s=load; fi\nprintf 'sample=0 0 0 @%s;\\n' \"$s\"; exit; }\nprintf '%s\\n' \"$m\" | awk -v p='${ledvm.sample}' '\n/^vllm:num_requests_(running|waiting)[{ ]/{b+=$NF;n++}\n/^vllm:generation_tokens_total[{ ]/{t+=$NF;g++}\n/^vllm:request_success_total\\{.*finished_reason=\"stop\"/{d+=$NF;f++}\n/^vllm:request_success_created\\{.*finished_reason=\"stop\"/{if($NF>e)e=int($NF)}\nEND{if(n<2||!g||!f||!e)exit 1;split(p,a);x=b?(e==a[1]&&t>a[2]?\"flow\":\"busy\"):\"idle\";if(a[4]==\"@load\"||a[4]==\"@off\"||(a[1]>0&&e!=a[1]))x=\"ready\";else if(!b&&e==a[1]&&d>a[3])x=\"done\";printf \"sample=%.0f %.0f %.0f @%s;\\n\",e,t,d,x}'"
    }
  ],
  "sources": [
    {
      "id": "agx_info",
      "label": "AGX_info",
      "type": "socketio",
      "enabled": true,
      "auto_discover": true,
      "poll_interval_ms": 0,
      "sio_url": "http://10.10.99.98:58090",
      "sio_event": "tegrastats_update",
      "reconnect_ms": 5000
    },
    {
      "id": "led-vm-temperature",
      "label": "灯效温度与有效性",
      "type": "rest",
      "enabled": true,
      "auto_discover": false,
      "poll_interval_ms": 500,
      "rest_url": "http://127.0.0.1/api/v1/automation/variables/list?prefix=agx_info.temperature.tj",
      "rest_method": "GET",
      "mappings": [
        {
          "path": "variables[0].value",
          "var": "ledvm.tj"
        },
        {
          "path": "variables[0].stale",
          "var": "ledvm.tj_stale"
        }
      ]
    },
    {
      "id": "led-vm-sample",
      "label": "灯效状态与有效性",
      "type": "rest",
      "enabled": true,
      "auto_discover": false,
      "poll_interval_ms": 400,
      "rest_url": "http://127.0.0.1/api/v1/automation/variables/list?prefix=led_vm_poll.extracted",
      "rest_method": "GET",
      "mappings": [
        {
          "path": "variables[0].value",
          "var": "ledvm.sample"
        },
        {
          "path": "variables[0].stale",
          "var": "ledvm.sample_stale"
        },
        {
          "path": "variables[0].age_ms",
          "var": "ledvm.sample_age"
        }
      ]
    },
    {
      "id": "led-vm-clock",
      "label": "灯效本地时钟",
      "type": "rest",
      "enabled": true,
      "auto_discover": false,
      "poll_interval_ms": 2000,
      "rest_url": "http://127.0.0.1/api/v1/time/info",
      "rest_method": "GET",
      "mappings": [
        {
          "path": "datetime",
          "var": "ledvm.clock"
        },
        {
          "path": "synced",
          "var": "ledvm.clock_synced"
        }
      ]
    },
    {
      "id": "led-vm-mode",
      "label": "灯板显示模式",
      "type": "rest",
      "enabled": true,
      "auto_discover": false,
      "poll_interval_ms": 1000,
      "rest_url": "http://127.0.0.1/api/v1/storage/list?path=/sdcard/animation/.led-mode",
      "rest_method": "GET",
      "mappings": [
        {
          "path": "entries[0].name",
          "var": "ledvm.control"
        }
      ]
    },
    {
      "id": "led-vm-playback-age",
      "label": "灯效实际播放计时",
      "type": "rest",
      "enabled": true,
      "auto_discover": false,
      "poll_interval_ms": 250,
      "rest_url": "http://127.0.0.1/api/v1/automation/variables/list?prefix=ledvm.active",
      "rest_method": "GET",
      "mappings": [
        {
          "path": "variables[0].value",
          "var": "ledvm.play_scene"
        },
        {
          "path": "variables[0].age_ms",
          "var": "ledvm.play_ms"
        }
      ]
    }
  ],
  "rules": [
    {
      "id": "led-vllm-idle-stop",
      "name": "vLLM 忙碌时停止蓝色呼吸",
      "icon": "",
      "enabled": false,
      "manual_trigger": false,
      "show_on_dashboard": false,
      "allow_manual_trigger": false,
      "cooldown_ms": 2000,
      "logic": "and",
      "conditions": [
        {
          "value": "busy",
          "variable": "vllm_idle.extracted",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": "success",
          "variable": "led_vllm_idle.status",
          "operator": "eq",
          "value_type": 4
        }
      ],
      "actions": [
        {
          "type": "cli",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "command": "led --clear --device matrix",
          "var_name": "led_vllm_idle",
          "timeout_ms": 0,
          "repeat_mode": "once"
        },
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "led_vllm_idle.status",
          "repeat_mode": "once",
          "condition": {
            "value": "success",
            "variable": "led_vllm_idle.status",
            "operator": "eq",
            "value_type": 4
          },
          "value_type": 4,
          "value": "pending"
        }
      ]
    },
    {
      "id": "led-vllm-idle",
      "name": "vLLM 空闲时播放蓝色呼吸",
      "icon": "",
      "enabled": true,
      "manual_trigger": false,
      "show_on_dashboard": false,
      "allow_manual_trigger": false,
      "cooldown_ms": 1000,
      "logic": "and",
      "conditions": [
        {
          "value": "on",
          "variable": "ledvm.control",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": false,
          "variable": "ledvm.tj_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.sample_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.hot",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": " @idle",
          "variable": "ledvm.sample",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": false,
          "variable": "ledvm.night",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": "idle",
          "variable": "ledvm.active",
          "operator": "ne",
          "value_type": 4
        },
        {
          "value": "",
          "variable": "ledvm.notice",
          "operator": "eq",
          "value_type": 4
        }
      ],
      "actions": [
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.io.status",
          "repeat_mode": "once",
          "value_type": 4,
          "value": "pending"
        },
        {
          "type": "cli",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "command": "led --image --device matrix --file /sdcard/animation/02_radial_breathe_32x32.gif",
          "var_name": "ledvm.io",
          "timeout_ms": 0,
          "repeat_mode": "once"
        },
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.active",
          "repeat_mode": "once",
          "condition": {
            "value": "success",
            "variable": "ledvm.io.status",
            "operator": "eq",
            "value_type": 4
          },
          "value_type": 4,
          "value": "idle"
        }
      ]
    },
    {
      "id": "led-vm-poll",
      "name": "灯板轮询 vLLM 状态",
      "icon": "",
      "enabled": true,
      "manual_trigger": false,
      "show_on_dashboard": false,
      "allow_manual_trigger": false,
      "cooldown_ms": 2400,
      "logic": "and",
      "conditions": [
        {
          "value": "setup",
          "variable": "ledvm.control",
          "operator": "ne",
          "value_type": 4
        }
      ],
      "actions": [
        {
          "type": "ssh_cmd_ref",
          "delay_ms": 0,
          "async": true,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "cmd_id": "led-vllm-sample",
          "repeat_mode": "once"
        }
      ]
    },
    {
      "id": "led-vm-night",
      "name": "灯效进入夜间",
      "icon": "",
      "enabled": true,
      "manual_trigger": false,
      "show_on_dashboard": false,
      "allow_manual_trigger": false,
      "cooldown_ms": 3000,
      "logic": "or",
      "conditions": [
        {
          "value": " 00:",
          "variable": "ledvm.clock",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": " 01:",
          "variable": "ledvm.clock",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": " 02:",
          "variable": "ledvm.clock",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": " 03:",
          "variable": "ledvm.clock",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": " 04:",
          "variable": "ledvm.clock",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": " 05:",
          "variable": "ledvm.clock",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": " 06:",
          "variable": "ledvm.clock",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": " 23:",
          "variable": "ledvm.clock",
          "operator": "contains",
          "value_type": 4
        }
      ],
      "actions": [
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.night",
          "repeat_mode": "once",
          "condition": {
            "value": true,
            "variable": "ledvm.clock_synced",
            "operator": "eq",
            "value_type": 1
          },
          "value_type": 1,
          "value": true
        }
      ]
    },
    {
      "id": "led-vm-day",
      "name": "灯效恢复日间",
      "icon": "",
      "enabled": true,
      "manual_trigger": false,
      "show_on_dashboard": false,
      "allow_manual_trigger": false,
      "cooldown_ms": 3000,
      "logic": "or",
      "conditions": [
        {
          "value": " 07:",
          "variable": "ledvm.clock",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": " 08:",
          "variable": "ledvm.clock",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": " 09:",
          "variable": "ledvm.clock",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": " 10:",
          "variable": "ledvm.clock",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": " 11:",
          "variable": "ledvm.clock",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": " 12:",
          "variable": "ledvm.clock",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": " 13:",
          "variable": "ledvm.clock",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": " 14:",
          "variable": "ledvm.clock",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": " 15:",
          "variable": "ledvm.clock",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": " 16:",
          "variable": "ledvm.clock",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": " 17:",
          "variable": "ledvm.clock",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": " 18:",
          "variable": "ledvm.clock",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": " 19:",
          "variable": "ledvm.clock",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": " 20:",
          "variable": "ledvm.clock",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": " 21:",
          "variable": "ledvm.clock",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": " 22:",
          "variable": "ledvm.clock",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": false,
          "variable": "ledvm.clock_synced",
          "operator": "eq",
          "value_type": 1
        }
      ],
      "actions": [
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.night",
          "repeat_mode": "once",
          "condition": {
            "value": true,
            "variable": "ledvm.night",
            "operator": "eq",
            "value_type": 1
          },
          "value_type": 1,
          "value": false
        }
      ]
    },
    {
      "id": "led-vm-hot-set",
      "name": "灯效高温进入",
      "icon": "",
      "enabled": true,
      "manual_trigger": false,
      "show_on_dashboard": false,
      "allow_manual_trigger": false,
      "cooldown_ms": 500,
      "logic": "and",
      "conditions": [
        {
          "value": false,
          "variable": "ledvm.tj_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.hot",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": 70,
          "variable": "ledvm.tj",
          "operator": "ge",
          "value_type": 2
        }
      ],
      "actions": [
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.hot",
          "repeat_mode": "once",
          "value_type": 1,
          "value": true
        }
      ]
    },
    {
      "id": "led-vm-hot-clear",
      "name": "灯效高温解除",
      "icon": "",
      "enabled": true,
      "manual_trigger": false,
      "show_on_dashboard": false,
      "allow_manual_trigger": false,
      "cooldown_ms": 500,
      "logic": "and",
      "conditions": [
        {
          "value": false,
          "variable": "ledvm.tj_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": true,
          "variable": "ledvm.hot",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": 68,
          "variable": "ledvm.tj",
          "operator": "le",
          "value_type": 2
        }
      ],
      "actions": [
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.hot",
          "repeat_mode": "once",
          "value_type": 1,
          "value": false
        }
      ]
    },
    {
      "id": "led-vm-hot",
      "name": "灯板：高温火花",
      "icon": "",
      "enabled": true,
      "manual_trigger": false,
      "show_on_dashboard": false,
      "allow_manual_trigger": false,
      "cooldown_ms": 1000,
      "logic": "and",
      "conditions": [
        {
          "value": "on",
          "variable": "ledvm.control",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": false,
          "variable": "ledvm.tj_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": true,
          "variable": "ledvm.hot",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": "hot",
          "variable": "ledvm.active",
          "operator": "ne",
          "value_type": 4
        }
      ],
      "actions": [
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.io.status",
          "repeat_mode": "once",
          "value_type": 4,
          "value": "pending"
        },
        {
          "type": "cli",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "command": "led --image --device matrix --file /sdcard/animation/01_ember_sparks_32x32.gif",
          "var_name": "ledvm.io",
          "timeout_ms": 0,
          "repeat_mode": "once"
        },
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.active",
          "repeat_mode": "once",
          "condition": {
            "value": "success",
            "variable": "ledvm.io.status",
            "operator": "eq",
            "value_type": 4
          },
          "value_type": 4,
          "value": "hot"
        }
      ]
    },
    {
      "id": "led-vm-tj-offline",
      "name": "灯板：98 温度数据掉线",
      "icon": "",
      "enabled": true,
      "manual_trigger": false,
      "show_on_dashboard": false,
      "allow_manual_trigger": false,
      "cooldown_ms": 1000,
      "logic": "and",
      "conditions": [
        {
          "value": "on",
          "variable": "ledvm.control",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": true,
          "variable": "ledvm.tj_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": "offline",
          "variable": "ledvm.active",
          "operator": "ne",
          "value_type": 4
        }
      ],
      "actions": [
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.io.status",
          "repeat_mode": "once",
          "value_type": 4,
          "value": "pending"
        },
        {
          "type": "cli",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "command": "led --image --device matrix --file /sdcard/animation/06_heartbeat_ecg_32x32.gif",
          "var_name": "ledvm.io",
          "timeout_ms": 0,
          "repeat_mode": "once"
        },
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.active",
          "repeat_mode": "once",
          "condition": {
            "value": "success",
            "variable": "ledvm.io.status",
            "operator": "eq",
            "value_type": 4
          },
          "value_type": 4,
          "value": "offline"
        }
      ]
    },
    {
      "id": "led-vm-metrics-offline",
      "name": "灯板：98 推理状态掉线",
      "icon": "",
      "enabled": true,
      "manual_trigger": false,
      "show_on_dashboard": false,
      "allow_manual_trigger": false,
      "cooldown_ms": 1000,
      "logic": "and",
      "conditions": [
        {
          "value": "on",
          "variable": "ledvm.control",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": false,
          "variable": "ledvm.tj_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.hot",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": true,
          "variable": "ledvm.sample_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": "offline",
          "variable": "ledvm.active",
          "operator": "ne",
          "value_type": 4
        }
      ],
      "actions": [
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.io.status",
          "repeat_mode": "once",
          "value_type": 4,
          "value": "pending"
        },
        {
          "type": "cli",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "command": "led --image --device matrix --file /sdcard/animation/06_heartbeat_ecg_32x32.gif",
          "var_name": "ledvm.io",
          "timeout_ms": 0,
          "repeat_mode": "once"
        },
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.active",
          "repeat_mode": "once",
          "condition": {
            "value": "success",
            "variable": "ledvm.io.status",
            "operator": "eq",
            "value_type": 4
          },
          "value_type": 4,
          "value": "offline"
        }
      ]
    },
    {
      "id": "led-vm-empty",
      "name": "灯板：推理状态无效",
      "icon": "",
      "enabled": true,
      "manual_trigger": false,
      "show_on_dashboard": false,
      "allow_manual_trigger": false,
      "cooldown_ms": 1000,
      "logic": "and",
      "conditions": [
        {
          "value": "on",
          "variable": "ledvm.control",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": false,
          "variable": "ledvm.tj_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.sample_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.hot",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": "",
          "variable": "ledvm.sample",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": "offline",
          "variable": "ledvm.active",
          "operator": "ne",
          "value_type": 4
        }
      ],
      "actions": [
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.io.status",
          "repeat_mode": "once",
          "value_type": 4,
          "value": "pending"
        },
        {
          "type": "cli",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "command": "led --image --device matrix --file /sdcard/animation/06_heartbeat_ecg_32x32.gif",
          "var_name": "ledvm.io",
          "timeout_ms": 0,
          "repeat_mode": "once"
        },
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.active",
          "repeat_mode": "once",
          "condition": {
            "value": "success",
            "variable": "ledvm.io.status",
            "operator": "eq",
            "value_type": 4
          },
          "value_type": 4,
          "value": "offline"
        }
      ]
    },
    {
      "id": "led-vm-loading",
      "name": "灯板：模型加载螺旋",
      "icon": "",
      "enabled": true,
      "manual_trigger": false,
      "show_on_dashboard": false,
      "allow_manual_trigger": false,
      "cooldown_ms": 1000,
      "logic": "and",
      "conditions": [
        {
          "value": "on",
          "variable": "ledvm.control",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": false,
          "variable": "ledvm.tj_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.sample_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.hot",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": " @load",
          "variable": "ledvm.sample",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": "load",
          "variable": "ledvm.active",
          "operator": "ne",
          "value_type": 4
        }
      ],
      "actions": [
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.io.status",
          "repeat_mode": "once",
          "value_type": 4,
          "value": "pending"
        },
        {
          "type": "cli",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "command": "led --image --device matrix --file /sdcard/animation/05_inward_spiral_32x32.gif",
          "var_name": "ledvm.io",
          "timeout_ms": 0,
          "repeat_mode": "once"
        },
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.active",
          "repeat_mode": "once",
          "condition": {
            "value": "success",
            "variable": "ledvm.io.status",
            "operator": "eq",
            "value_type": 4
          },
          "value_type": 4,
          "value": "load"
        }
      ]
    },
    {
      "id": "led-vm-ready",
      "name": "灯板：启动完成火箭",
      "icon": "",
      "enabled": true,
      "manual_trigger": false,
      "show_on_dashboard": false,
      "allow_manual_trigger": false,
      "cooldown_ms": 1000,
      "logic": "and",
      "conditions": [
        {
          "value": "on",
          "variable": "ledvm.control",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": false,
          "variable": "ledvm.tj_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.sample_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.hot",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": " @ready",
          "variable": "ledvm.sample",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": 2050,
          "variable": "ledvm.sample_age",
          "operator": "lt",
          "value_type": 2
        },
        {
          "value": "ready",
          "variable": "ledvm.active",
          "operator": "ne",
          "value_type": 4
        }
      ],
      "actions": [
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.io.status",
          "repeat_mode": "once",
          "value_type": 4,
          "value": "pending"
        },
        {
          "type": "cli",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "command": "led --image --device matrix --file /sdcard/animation/05_deploying_32x32.gif",
          "var_name": "ledvm.io",
          "timeout_ms": 0,
          "repeat_mode": "once"
        },
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.active",
          "repeat_mode": "once",
          "condition": {
            "value": "success",
            "variable": "ledvm.io.status",
            "operator": "eq",
            "value_type": 4
          },
          "value_type": 4,
          "value": "ready"
        },
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.notice",
          "repeat_mode": "once",
          "condition": {
            "value": "success",
            "variable": "ledvm.io.status",
            "operator": "eq",
            "value_type": 4
          },
          "value_type": 4,
          "value": "ready"
        }
      ]
    },
    {
      "id": "led-vm-done",
      "name": "灯板：正常完成对勾",
      "icon": "",
      "enabled": true,
      "manual_trigger": false,
      "show_on_dashboard": false,
      "allow_manual_trigger": false,
      "cooldown_ms": 1000,
      "logic": "and",
      "conditions": [
        {
          "value": "on",
          "variable": "ledvm.control",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": false,
          "variable": "ledvm.tj_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.sample_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.hot",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": " @done",
          "variable": "ledvm.sample",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": 1550,
          "variable": "ledvm.sample_age",
          "operator": "lt",
          "value_type": 2
        },
        {
          "value": "done",
          "variable": "ledvm.active",
          "operator": "ne",
          "value_type": 4
        }
      ],
      "actions": [
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.io.status",
          "repeat_mode": "once",
          "value_type": 4,
          "value": "pending"
        },
        {
          "type": "cli",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "command": "led --image --device matrix --file /sdcard/animation/06_done_32x32.gif",
          "var_name": "ledvm.io",
          "timeout_ms": 0,
          "repeat_mode": "once"
        },
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.active",
          "repeat_mode": "once",
          "condition": {
            "value": "success",
            "variable": "ledvm.io.status",
            "operator": "eq",
            "value_type": 4
          },
          "value_type": 4,
          "value": "done"
        },
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.notice",
          "repeat_mode": "once",
          "condition": {
            "value": "success",
            "variable": "ledvm.io.status",
            "operator": "eq",
            "value_type": 4
          },
          "value_type": 4,
          "value": "done"
        }
      ]
    },
    {
      "id": "led-vm-flow",
      "name": "灯板：输出 token 流光",
      "icon": "",
      "enabled": true,
      "manual_trigger": false,
      "show_on_dashboard": false,
      "allow_manual_trigger": false,
      "cooldown_ms": 1000,
      "logic": "and",
      "conditions": [
        {
          "value": "on",
          "variable": "ledvm.control",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": false,
          "variable": "ledvm.tj_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.sample_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.hot",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": " @flow",
          "variable": "ledvm.sample",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": "flow",
          "variable": "ledvm.active",
          "operator": "ne",
          "value_type": 4
        }
      ],
      "actions": [
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.io.status",
          "repeat_mode": "once",
          "value_type": 4,
          "value": "pending"
        },
        {
          "type": "cli",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "command": "led --image --device matrix --file /sdcard/animation/07_ribbon_loop_32x32.gif",
          "var_name": "ledvm.io",
          "timeout_ms": 0,
          "repeat_mode": "once"
        },
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.active",
          "repeat_mode": "once",
          "condition": {
            "value": "success",
            "variable": "ledvm.io.status",
            "operator": "eq",
            "value_type": 4
          },
          "value_type": 4,
          "value": "flow"
        }
      ]
    },
    {
      "id": "led-vm-busy",
      "name": "灯板：推理忙碌双弧",
      "icon": "",
      "enabled": true,
      "manual_trigger": false,
      "show_on_dashboard": false,
      "allow_manual_trigger": false,
      "cooldown_ms": 1000,
      "logic": "and",
      "conditions": [
        {
          "value": "on",
          "variable": "ledvm.control",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": false,
          "variable": "ledvm.tj_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.sample_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.hot",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": " @busy",
          "variable": "ledvm.sample",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": "busy",
          "variable": "ledvm.active",
          "operator": "ne",
          "value_type": 4
        }
      ],
      "actions": [
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.io.status",
          "repeat_mode": "once",
          "value_type": 4,
          "value": "pending"
        },
        {
          "type": "cli",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "command": "led --image --device matrix --file /sdcard/animation/04_halo_pendulum_32x32.gif",
          "var_name": "ledvm.io",
          "timeout_ms": 0,
          "repeat_mode": "once"
        },
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.active",
          "repeat_mode": "once",
          "condition": {
            "value": "success",
            "variable": "ledvm.io.status",
            "operator": "eq",
            "value_type": 4
          },
          "value_type": 4,
          "value": "busy"
        }
      ]
    },
    {
      "id": "led-vm-night-idle",
      "name": "灯板：夜间空闲游走",
      "icon": "",
      "enabled": true,
      "manual_trigger": false,
      "show_on_dashboard": false,
      "allow_manual_trigger": false,
      "cooldown_ms": 1000,
      "logic": "and",
      "conditions": [
        {
          "value": "on",
          "variable": "ledvm.control",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": false,
          "variable": "ledvm.tj_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.sample_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.hot",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": " @idle",
          "variable": "ledvm.sample",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": true,
          "variable": "ledvm.night",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": "night",
          "variable": "ledvm.active",
          "operator": "ne",
          "value_type": 4
        },
        {
          "value": "",
          "variable": "ledvm.notice",
          "operator": "eq",
          "value_type": 4
        }
      ],
      "actions": [
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.io.status",
          "repeat_mode": "once",
          "value_type": 4,
          "value": "pending"
        },
        {
          "type": "cli",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "command": "led --image --device matrix --file /sdcard/animation/08_glider_life_32x32.gif",
          "var_name": "ledvm.io",
          "timeout_ms": 0,
          "repeat_mode": "once"
        },
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.active",
          "repeat_mode": "once",
          "condition": {
            "value": "success",
            "variable": "ledvm.io.status",
            "operator": "eq",
            "value_type": 4
          },
          "value_type": 4,
          "value": "night"
        }
      ]
    },
    {
      "id": "led-vm-off",
      "name": "灯板：模型未运行时清屏",
      "icon": "",
      "enabled": true,
      "manual_trigger": false,
      "show_on_dashboard": false,
      "allow_manual_trigger": false,
      "cooldown_ms": 1000,
      "logic": "and",
      "conditions": [
        {
          "value": "on",
          "variable": "ledvm.control",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": false,
          "variable": "ledvm.tj_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.sample_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.hot",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": " @off",
          "variable": "ledvm.sample",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": "off",
          "variable": "ledvm.active",
          "operator": "ne",
          "value_type": 4
        }
      ],
      "actions": [
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.io.status",
          "repeat_mode": "once",
          "value_type": 4,
          "value": "pending"
        },
        {
          "type": "cli",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "command": "led --clear --device matrix",
          "var_name": "ledvm.io",
          "timeout_ms": 0,
          "repeat_mode": "once"
        },
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.active",
          "repeat_mode": "once",
          "condition": {
            "value": "success",
            "variable": "ledvm.io.status",
            "operator": "eq",
            "value_type": 4
          },
          "value_type": 4,
          "value": "off"
        }
      ]
    },
    {
      "id": "led-vm-ready-idle",
      "name": "灯板：ready 提示结束后恢复待机",
      "icon": "",
      "enabled": true,
      "manual_trigger": false,
      "show_on_dashboard": false,
      "allow_manual_trigger": false,
      "cooldown_ms": 1000,
      "logic": "and",
      "conditions": [
        {
          "value": "on",
          "variable": "ledvm.control",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": false,
          "variable": "ledvm.tj_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.sample_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.hot",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": " @ready",
          "variable": "ledvm.sample",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": 2050,
          "variable": "ledvm.sample_age",
          "operator": "ge",
          "value_type": 2
        },
        {
          "value": false,
          "variable": "ledvm.night",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": "idle",
          "variable": "ledvm.active",
          "operator": "ne",
          "value_type": 4
        },
        {
          "value": "",
          "variable": "ledvm.notice",
          "operator": "eq",
          "value_type": 4
        }
      ],
      "actions": [
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.io.status",
          "repeat_mode": "once",
          "value_type": 4,
          "value": "pending"
        },
        {
          "type": "cli",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "command": "led --image --device matrix --file /sdcard/animation/02_radial_breathe_32x32.gif",
          "var_name": "ledvm.io",
          "timeout_ms": 0,
          "repeat_mode": "once"
        },
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.active",
          "repeat_mode": "once",
          "condition": {
            "value": "success",
            "variable": "ledvm.io.status",
            "operator": "eq",
            "value_type": 4
          },
          "value_type": 4,
          "value": "idle"
        }
      ]
    },
    {
      "id": "led-vm-ready-night",
      "name": "灯板：ready 提示结束后恢复待机",
      "icon": "",
      "enabled": true,
      "manual_trigger": false,
      "show_on_dashboard": false,
      "allow_manual_trigger": false,
      "cooldown_ms": 1000,
      "logic": "and",
      "conditions": [
        {
          "value": "on",
          "variable": "ledvm.control",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": false,
          "variable": "ledvm.tj_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.sample_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.hot",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": " @ready",
          "variable": "ledvm.sample",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": 2050,
          "variable": "ledvm.sample_age",
          "operator": "ge",
          "value_type": 2
        },
        {
          "value": true,
          "variable": "ledvm.night",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": "night",
          "variable": "ledvm.active",
          "operator": "ne",
          "value_type": 4
        },
        {
          "value": "",
          "variable": "ledvm.notice",
          "operator": "eq",
          "value_type": 4
        }
      ],
      "actions": [
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.io.status",
          "repeat_mode": "once",
          "value_type": 4,
          "value": "pending"
        },
        {
          "type": "cli",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "command": "led --image --device matrix --file /sdcard/animation/08_glider_life_32x32.gif",
          "var_name": "ledvm.io",
          "timeout_ms": 0,
          "repeat_mode": "once"
        },
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.active",
          "repeat_mode": "once",
          "condition": {
            "value": "success",
            "variable": "ledvm.io.status",
            "operator": "eq",
            "value_type": 4
          },
          "value_type": 4,
          "value": "night"
        }
      ]
    },
    {
      "id": "led-vm-done-idle",
      "name": "灯板：done 提示结束后恢复待机",
      "icon": "",
      "enabled": true,
      "manual_trigger": false,
      "show_on_dashboard": false,
      "allow_manual_trigger": false,
      "cooldown_ms": 1000,
      "logic": "and",
      "conditions": [
        {
          "value": "on",
          "variable": "ledvm.control",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": false,
          "variable": "ledvm.tj_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.sample_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.hot",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": " @done",
          "variable": "ledvm.sample",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": 1550,
          "variable": "ledvm.sample_age",
          "operator": "ge",
          "value_type": 2
        },
        {
          "value": false,
          "variable": "ledvm.night",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": "idle",
          "variable": "ledvm.active",
          "operator": "ne",
          "value_type": 4
        },
        {
          "value": "",
          "variable": "ledvm.notice",
          "operator": "eq",
          "value_type": 4
        }
      ],
      "actions": [
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.io.status",
          "repeat_mode": "once",
          "value_type": 4,
          "value": "pending"
        },
        {
          "type": "cli",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "command": "led --image --device matrix --file /sdcard/animation/02_radial_breathe_32x32.gif",
          "var_name": "ledvm.io",
          "timeout_ms": 0,
          "repeat_mode": "once"
        },
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.active",
          "repeat_mode": "once",
          "condition": {
            "value": "success",
            "variable": "ledvm.io.status",
            "operator": "eq",
            "value_type": 4
          },
          "value_type": 4,
          "value": "idle"
        }
      ]
    },
    {
      "id": "led-vm-done-night",
      "name": "灯板：done 提示结束后恢复待机",
      "icon": "",
      "enabled": true,
      "manual_trigger": false,
      "show_on_dashboard": false,
      "allow_manual_trigger": false,
      "cooldown_ms": 1000,
      "logic": "and",
      "conditions": [
        {
          "value": "on",
          "variable": "ledvm.control",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": false,
          "variable": "ledvm.tj_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.sample_stale",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": false,
          "variable": "ledvm.hot",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": " @done",
          "variable": "ledvm.sample",
          "operator": "contains",
          "value_type": 4
        },
        {
          "value": 1550,
          "variable": "ledvm.sample_age",
          "operator": "ge",
          "value_type": 2
        },
        {
          "value": true,
          "variable": "ledvm.night",
          "operator": "eq",
          "value_type": 1
        },
        {
          "value": "night",
          "variable": "ledvm.active",
          "operator": "ne",
          "value_type": 4
        },
        {
          "value": "",
          "variable": "ledvm.notice",
          "operator": "eq",
          "value_type": 4
        }
      ],
      "actions": [
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.io.status",
          "repeat_mode": "once",
          "value_type": 4,
          "value": "pending"
        },
        {
          "type": "cli",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "command": "led --image --device matrix --file /sdcard/animation/08_glider_life_32x32.gif",
          "var_name": "ledvm.io",
          "timeout_ms": 0,
          "repeat_mode": "once"
        },
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.active",
          "repeat_mode": "once",
          "condition": {
            "value": "success",
            "variable": "ledvm.io.status",
            "operator": "eq",
            "value_type": 4
          },
          "value_type": 4,
          "value": "night"
        }
      ]
    },
    {
      "id": "led-vm-restore",
      "name": "恢复自动灯效",
      "icon": "ri-refresh-line",
      "enabled": true,
      "manual_trigger": true,
      "show_on_dashboard": true,
      "allow_manual_trigger": true,
      "cooldown_ms": 0,
      "logic": "and",
      "conditions": [],
      "actions": [
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.mode_write.status",
          "repeat_mode": "once",
          "value_type": 4,
          "value": "pending"
        },
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.active",
          "repeat_mode": "once",
          "condition": {
            "value": "on",
            "variable": "ledvm.control",
            "operator": "eq",
            "value_type": 4
          },
          "value_type": 4,
          "value": ""
        },
        {
          "type": "cli",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "command": "mv /sdcard/animation/.led-mode/manual /sdcard/animation/.led-mode/on",
          "var_name": "ledvm.mode_write",
          "timeout_ms": 0,
          "repeat_mode": "once",
          "condition": {
            "value": "manual",
            "variable": "ledvm.control",
            "operator": "eq",
            "value_type": 4
          }
        },
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.active",
          "repeat_mode": "once",
          "condition": {
            "value": "success",
            "variable": "ledvm.mode_write.status",
            "operator": "eq",
            "value_type": 4
          },
          "value_type": 4,
          "value": ""
        },
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.control",
          "repeat_mode": "once",
          "condition": {
            "value": "success",
            "variable": "ledvm.mode_write.status",
            "operator": "eq",
            "value_type": 4
          },
          "value_type": 4,
          "value": "on"
        }
      ]
    },
    {
      "id": "led-vm-pause",
      "name": "暂停自动灯效",
      "icon": "ri-stop-circle-line",
      "enabled": true,
      "manual_trigger": true,
      "show_on_dashboard": true,
      "allow_manual_trigger": true,
      "cooldown_ms": 0,
      "logic": "and",
      "conditions": [],
      "actions": [
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.mode_write.status",
          "repeat_mode": "once",
          "value_type": 4,
          "value": "pending"
        },
        {
          "type": "cli",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "command": "mv /sdcard/animation/.led-mode/on /sdcard/animation/.led-mode/manual",
          "var_name": "ledvm.mode_write",
          "timeout_ms": 0,
          "repeat_mode": "once",
          "condition": {
            "value": "on",
            "variable": "ledvm.control",
            "operator": "eq",
            "value_type": 4
          }
        },
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.control",
          "repeat_mode": "once",
          "condition": {
            "value": "success",
            "variable": "ledvm.mode_write.status",
            "operator": "eq",
            "value_type": 4
          },
          "value_type": 4,
          "value": "manual"
        },
        {
          "type": "cli",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "command": "led --stop-effect --device matrix",
          "var_name": "ledvm.mode_write",
          "timeout_ms": 0,
          "repeat_mode": "once",
          "condition": {
            "value": "success",
            "variable": "ledvm.mode_write.status",
            "operator": "eq",
            "value_type": 4
          }
        },
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.active",
          "repeat_mode": "once",
          "condition": {
            "value": "success",
            "variable": "ledvm.mode_write.status",
            "operator": "eq",
            "value_type": 4
          },
          "value_type": 4,
          "value": ""
        }
      ]
    },
    {
      "id": "led-vm-notice-ready-end",
      "name": "火箭完整播放后允许回待机",
      "icon": "",
      "enabled": true,
      "manual_trigger": false,
      "show_on_dashboard": false,
      "allow_manual_trigger": false,
      "cooldown_ms": 0,
      "logic": "and",
      "conditions": [
        {
          "value": "on",
          "variable": "ledvm.control",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": "ready",
          "variable": "ledvm.notice",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": "ready",
          "variable": "ledvm.active",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": "ready",
          "variable": "ledvm.play_scene",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": 2700,
          "variable": "ledvm.play_ms",
          "operator": "ge",
          "value_type": 2
        }
      ],
      "actions": [
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.notice",
          "repeat_mode": "once",
          "value_type": 4,
          "value": ""
        }
      ]
    },
    {
      "id": "led-vm-notice-done-end",
      "name": "对勾停留后允许回待机",
      "icon": "",
      "enabled": true,
      "manual_trigger": false,
      "show_on_dashboard": false,
      "allow_manual_trigger": false,
      "cooldown_ms": 0,
      "logic": "and",
      "conditions": [
        {
          "value": "on",
          "variable": "ledvm.control",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": "done",
          "variable": "ledvm.notice",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": "done",
          "variable": "ledvm.active",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": "done",
          "variable": "ledvm.play_scene",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": 3200,
          "variable": "ledvm.play_ms",
          "operator": "ge",
          "value_type": 2
        }
      ],
      "actions": [
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.notice",
          "repeat_mode": "once",
          "value_type": 4,
          "value": ""
        }
      ]
    },
    {
      "id": "led-vm-notice-cancel",
      "name": "灯效切到其它状态时释放提示",
      "icon": "",
      "enabled": true,
      "manual_trigger": false,
      "show_on_dashboard": false,
      "allow_manual_trigger": false,
      "cooldown_ms": 0,
      "logic": "and",
      "conditions": [
        {
          "value": "on",
          "variable": "ledvm.control",
          "operator": "eq",
          "value_type": 4
        },
        {
          "value": "",
          "variable": "ledvm.notice",
          "operator": "ne",
          "value_type": 4
        },
        {
          "value": "ready",
          "variable": "ledvm.active",
          "operator": "ne",
          "value_type": 4
        },
        {
          "value": "done",
          "variable": "ledvm.active",
          "operator": "ne",
          "value_type": 4
        }
      ],
      "actions": [
        {
          "type": "set_var",
          "delay_ms": 0,
          "async": false,
          "repeat_count": 0,
          "repeat_interval_ms": 0,
          "template_id": "",
          "variable": "ledvm.notice",
          "repeat_mode": "once",
          "value_type": 4,
          "value": ""
        }
      ]
    }
  ]
}
```
<!-- END RM01_NATIVE_CONFIG -->

## 附录 B　板载 GIF 压缩包

下面是 9 张板上 GIF 的 ZIP 二进制数据。SHA-256 以附录 A 为准。

<!-- BEGIN RM01_GIF_ZIP_BASE64 -->
```text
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
J0OWeHW12RpR+fm6BD1fGtPlAAijOTqeNeVoER58VS32wVKc2LIlfnVSkPL8aA/PV4UWGpq5yNDv
Z/1gMHF4c6OI88ek1ruyuvWxRw1YE9/eFJAIM5E+5fRRFQk8XIo9o4oKg27/A1BLAQIUAxQAAAAI
AJixfF1OeMAoPhgAAP0kAAAjAAAAAAAAAAAAAACAAQAAAABhbmltYXRpb24vMDFfZW1iZXJfc3Bh
cmtzXzMyeDMyLmdpZlBLAQIUAxQAAAAIAJixfF3le8GLoAcAAJkVAAAlAAAAAAAAAAAAAACAAX8Y
AABhbmltYXRpb24vMDJfcmFkaWFsX2JyZWF0aGVfMzJ4MzIuZ2lmUEsBAhQDFAAAAAgAmLF8XUJu
j6wDEQAAyx4AACQAAAAAAAAAAAAAAIABYiAAAGFuaW1hdGlvbi8wNF9oYWxvX3BlbmR1bHVtXzMy
eDMyLmdpZlBLAQIUAxQAAAAIAJixfF2zIuNQJgUAACULAAAgAAAAAAAAAAAAAACAAacxAABhbmlt
YXRpb24vMDVfZGVwbG95aW5nXzMyeDMyLmdpZlBLAQIUAxQAAAAIAJixfF2HFhqvVg4AABAbAAAk
AAAAAAAAAAAAAACAAQs3AABhbmltYXRpb24vMDVfaW53YXJkX3NwaXJhbF8zMngzMi5naWZQSwEC
FAMUAAAACACYsXxd7e6k/1UIAABPDQAAGwAAAAAAAAAAAAAAgAGjRQAAYW5pbWF0aW9uLzA2X2Rv
bmVfMzJ4MzIuZ2lmUEsBAhQDFAAAAAgAmLF8XVzclZxKAwAArxcAACQAAAAAAAAAAAAAAIABMU4A
AGFuaW1hdGlvbi8wNl9oZWFydGJlYXRfZWNnXzMyeDMyLmdpZlBLAQIUAxQAAAAIAJixfF3wtBGS
3xEAAAcgAAAiAAAAAAAAAAAAAACAAb1RAABhbmltYXRpb24vMDdfcmliYm9uX2xvb3BfMzJ4MzIu
Z2lmUEsBAhQDFAAAAAgAmLF8XbVJRicrBwAAbA8AACIAAAAAAAAAAAAAAIAB3GMAAGFuaW1hdGlv
bi8wOF9nbGlkZXJfbGlmZV8zMngzMi5naWZQSwUGAAAAAAkACQDRAgAAR2sAAAAA
```
<!-- END RM01_GIF_ZIP_BASE64 -->
