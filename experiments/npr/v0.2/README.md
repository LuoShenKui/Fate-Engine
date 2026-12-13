# Fate NPR Core v0.2 — 可编程赛璐璐

## 快速启动

保留四份 HTML、core/ 及 evidence/ 的相对目录。允许 WebGL 的本地浏览器环境下，在解压后的根目录运行：

```bash
# 启动只监听本机的静态文件服务器；不要单独移动 HTML。
python3 -m http.server 8000 --bind 127.0.0.1
```

访问 `http://127.0.0.1:8000/Fate-NPR-3-Styles.html`。A/B/C/D 为历史风格；五阶自定义（Programmable Cel）为新增配置。打开右侧「可编程 Ramp 编辑器」，修改 JSON 后应用，也可导出。其余三个原型同样接入，保留原有演出和轨道。编辑值不会跨刷新自动保存，请导出 JSON；刷新后若选中五阶风格，会恢复示例配置。

## 模块

- `core/npr-core.js`：v0.1 原始风格与三个历史 GLSL 变体，不修改。
- `core/ramp.js`：1–8 阶、每阶线性 RGB 倍率（0–4，允许 HDR）、独立阈值（0–1 内部）、独立半过渡宽度（0–0.5）、导数 AA 开关、CPU 参考采样器、固定 uniform 数组与 GLSL 注入。重叠过渡按从暗到亮依次混合，不保证每阶形成完整平台。最终颜色仍受各材质高光、面影、补光和后处理影响；纯色带验收关闭这些影响。旧模式保留原来的公式；可编程模式中的眼/线材质也尊重色带。
- `core/materials.js`：共享 Three.js 表面、描边工厂、语义解析及 uniform 更新。mesh.userData.fateRole > material.userData.fateRole > VRoid 命名回退；支持 cloth/face/eye/hair/line/accent，未知显式标签报错；仍不是通用 glTF/VRM 导入器。反壳描边保持原实现，未实现屏幕恒宽、内线、通用透明排序。
- `core/ramp-panel.js`：配置编辑、校验、应用、导出。
- `core/model.js`：原有共享模型数据；生产发行前复核许可。
- `tests/migrate-v02.py`：从原 v0.1 解压目录复现 HTML 接入；参数为 v0.1 根目录，不要用当前目录覆盖自己。
- `tests/ramp.mjs`：30 项 CPU/配置/工厂/接入断言并导出 GLSL 和像素夹具。
- `tests/gl_pixels.py`：Mesa EGL 离屏 OpenGL 测试，直接编译实际 GLSL、像素比较、旧分支回归。
- `tests/regression.py`：完整浏览器集成测试（需要 Playwright/Pillow 和允许本地页面的 Chromium）。
- `evidence/`：真实测试记录及 ramp-pixels.png（从 OpenGL framebuffer 读取的 10 组色带，不是角色截图）。
- `legacy-tools/` 与 `evidence-v01/`：历史测试脚本和证据，只供追溯，不能作为本版本测试入口。

## 配置示例

```json
{
  "version": 1,
  "default": {
    "colors": [[0.2, 0.25, 0.4], [0.65, 0.6, 0.7], [1.04, 1.02, 1.0]],
    "thresholds": [0.35, 0.72],
    "softness": [0.01, 0.025],
    "antialias": true
  },
  "byRole": {}
}
```

colors 从暗到亮排列，每组三个线性 RGB 倍率；阈值必须严格递增且数量为颜色数减一，softness 同长度；单色阶使用空数组。byRole 可放入 face、hair 等完整色带对象，未覆盖的材质使用 default。此接口是 v1 Ramp 配置，不是完整风格包 ABI。

## 验收复现

```bash
# 1. CPU 参考和工厂测试，生成离屏测试输入。
node tests/ramp.mjs
# 2. Linux Mesa EGL + libGL + Pillow，执行真实离屏像素测试。
python3 tests/gl_pixels.py
# 3. 原始五个 HTML 的目录用于完整场景对照。
export FATE_SOURCE=/path/to/originals
# 4. 需要可访问回环 HTTP 的浏览器；输出真实截图和差异。
CHROMIUM=/usr/bin/chromium python3 tests/regression.py
```

本次实测：30/30 CPU/工厂/接入断言、9/9 JS/HTML 主脚本语法、3/3 完整 Shader 变体编译链接、10/10 Ramp 像素测试（8 bit 最大通道误差 1）、54/54 兼容分支固定夹具（最大通道误差 0）。运行环境 Mesa 25.0.7 llvmpipe 软件 OpenGL 4.5。不是显卡性能测量，不代表 WebGL 或 VRM 画面等价。9/9 浏览器尝试因 ERR_BLOCKED_BY_ADMINISTRATOR 阻塞，完整角色/场景视觉验收未执行。没有修改或规避浏览器访问策略。下一阶段优先完整集成回归及面部 SDF、头发方向与眼睛材质；正式引擎后端未定。
