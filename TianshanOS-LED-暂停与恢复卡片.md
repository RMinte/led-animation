# TianshanOS 自动灯效的暂停与恢复

入口在 **系统 → 设备面板**。点「暂停自动灯效」卡片上的 **启动**，再按原来的方式选图、点「保存配置」。想切回时，点「恢复自动灯效」卡片上的 **启动**。

## 1. 准备显示模式

这两个卡片接在已有的 LED 自动化上。自动播放规则统一要求 `ledvm.control == "on"`，`ledvm.active` 用来记录当前自动灯效。

1. 在 TF 卡新建 `/sdcard/animation/.led-mode/on`。这个空目录表示自动模式。暂停时会把 `on` 改名为 `manual`。同一时间只保留一个模式目录。
2. 新建 REST 数据源 `led-vm-mode`，每 1000 ms 用 GET 读取 `http://127.0.0.1/api/v1/storage/list?path=/sdcard/animation/.led-mode`。把 `entries[0].name` 映射到 `ledvm.control`。
3. 确认数据源能读出 `on` 后，将 `ledvm.control` 的保存初始值设为 `setup`。这样开机先等 TF 卡返回模式，再决定要不要播放。新增一个字符串变量 `ledvm.mode_write.status`，初始值为 `pending`，用于接收下面命令的执行结果。

## 2. 建立两个卡片

卡片来自 **自动化 → 规则**。两个规则都设为 **启用、仅手动触发、允许手动触发、显示在设备面板**。规则本身的触发条件留空，下面的条件填在各动作上。每个动作同步执行一次。表里的命令用 **CLI 命令**，输出变量名前缀填 `ledvm.mode_write`。

实际配置是通过 TianshanOS 原生 API `POST /api/v1/automation/rules/add` 写入的，动作直接放在规则的 `actions` 里。修改已有规则用 `/api/v1/automation/rules/update`。保存时带上当前的 `active_version`。这两个规则需要将 `ledvm.active` 设为空字符串，网页的「设置变量」模板会拦截空值，因此复建时可沿用 API。

### 暂停自动灯效

规则 ID 为 `led-vm-pause`。

| 顺序 | 动作 | 执行条件 |
|---|---|---|
| 1 | 把 `ledvm.mode_write.status` 设为 `pending` | 直接执行 |
| 2 | `mv /sdcard/animation/.led-mode/on /sdcard/animation/.led-mode/manual` | `ledvm.control == "on"` |
| 3 | 把 `ledvm.control` 设为 `manual` | `ledvm.mode_write.status == "success"` |
| 4 | `led --stop-effect --device matrix` | `ledvm.mode_write.status == "success"` |
| 5 | 把 `ledvm.active` 设为空字符串 | `ledvm.mode_write.status == "success"` |

第 4 步会停住已经在循环的 GIF。已经处于手动模式时再点暂停，正在显示的自定义图片会继续显示。

### 恢复自动灯效

规则 ID 为 `led-vm-restore`。

| 顺序 | 动作 | 执行条件 |
|---|---|---|
| 1 | 把 `ledvm.mode_write.status` 设为 `pending` | 直接执行 |
| 2 | 把 `ledvm.active` 设为空字符串 | `ledvm.control == "on"` |
| 3 | `mv /sdcard/animation/.led-mode/manual /sdcard/animation/.led-mode/on` | `ledvm.control == "manual"` |
| 4 | 把 `ledvm.active` 设为空字符串 | `ledvm.mode_write.status == "success"` |
| 5 | 把 `ledvm.control` 设为 `on` | `ledvm.mode_write.status == "success"` |

清空播放记录后，自动化会按当前状态重新选图。两张卡片都只切换显示模式，用户在「保存配置」里设定的开机画面仍可独立保留。
