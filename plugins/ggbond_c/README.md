# `ggbond_c` — 猪猪侠 · 五灵超星（纯 C99 `.so` 布局插件原型）

基于 `zeewho-labs/themes` 中 `com.zeewho.style.ggbond` 的三区电摩仪表视觉架构，翻译为**零 `malloc`、零第三方图形库、仅 17.4 KiB 代码体积**的纯 C99 动态库布局插件原型，面向 AE5i MiniDash v4（SPHE8368-U）原生加载。

![preview](preview.png)

## 目录说明

- `minidash_plugin_abi.h`：车机宿主与插件之间的稳定 C ABI 契约（定长 `MiniDashTelemetry`、14 个基础绘图函数指针表 `MiniDashHostApi`、唯一导出入口 `minidash_theme_entry`）。
- `theme_ggbond.c`：完整布局实现（状态阻尼、中央 270° 五灵锁主表、护目镜头盔冠冕、末端五角星、切角机甲四翼卡、10 格电量条、随速旋转棒棒糖与双向功率条、双轮胎压专卡、车况底栏）；所有复杂几何均拆解为 `fill_triangle` / `draw_line` / `fill_circle` / `draw_arc`，车机端无需引入 PlutoVG / SVG / JS / WASM 运行时。
- `render_preview.py`：通过 `ctypes` 直接调用编译产物验证真实 C ABI 并输出 `1024×600` 预览图。
- `preview.png`：由 `theme_ggbond.c` 实测渲染的 `1024×600` 预览图（未提供 `hero.png` 时自动降级为内置五灵超星徽章）。

## 本地预览

需本机有 `gcc` 与 Python Pillow (`pip install pillow`)：

```powershell
python plugins/ggbond_c/render_preview.py
# 如需在底部胸章加载自定义圆形角色图：
python plugins/ggbond_c/render_preview.py --hero path/to/hero.png --out plugins/ggbond_c/preview.png
```

## 交叉编译为车机 ARM Linux `layout.so`

```sh
# hardfp (arm-linux-gnueabihf)
arm-linux-gnueabihf-gcc -std=c99 -Os -fPIC -fvisibility=hidden -shared \
  -Wall -Wextra -Werror \
  plugins/ggbond_c/theme_ggbond.c -lm -o layout_ggbond_armhf.so
arm-linux-gnueabihf-strip --strip-unneeded layout_ggbond_armhf.so

# softfp (arm-linux-gnueabi)
arm-linux-gnueabi-gcc -std=c99 -Os -fPIC -fvisibility=hidden -shared \
  -Wall -Wextra -Werror \
  plugins/ggbond_c/theme_ggbond.c -lm -o layout_ggbond_armel.so
arm-linux-gnueabi-strip --strip-unneeded layout_ggbond_armel.so
```

仓库已附带 GitHub Actions 工作流 `.github/workflows/build-ggbond-plugin.yml`，在 PR / Push 时自动验证本地渲染、检查零堆分配符号并产出 ARM `armhf` / `armel` `.so` 制品。

## 车机端接入安全要求

- **签名校验**：车机固件在 `dlopen` 前必须使用内置公钥校验 `layout.so` 签名，禁止加载未签名二进制。
- **分区挂载**：确认加载路径所在分区未挂载 `noexec`。
- **防变砖兜底**：首次热加载建议在短命子进程中试跑 `on_init` + 首帧 `on_render`（带超时），并与现有 Boot-Guard 连续崩溃自动回退 `hypermi` 联动。
- **安全层接管**：转向灯、故障弹窗、OTA 进度条与电容触摸热区仍由车机主程序在插件渲染完成后统一叠加。
