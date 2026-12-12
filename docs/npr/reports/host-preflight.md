# Unity 宿主集中验收预检

| 检查 | 已有证据 | 不能据此宣告 |
| --- | --- | --- |
| URP 17 原生描边 | 430ac62：颜色读写、深度只读的 Raster pass；与原 ShaderLab `ZWrite Off` 和材质槽契约对照；URP 14 旧回调保留。 | Unity 编译、描边实际宽度、画面通过 |
| H01 / H02 准备 | 真实 `unity/` 在固定 Git SHA 上成功 staged，原适配器源文件保留；Python 回归验证路径、哈希、防假阳性检查；验证工具不存在时不产生通过报告。 | 能运行已授权的 Unity；编译/功能/视觉均 blocked |
| H03 准备 | CC0 Shino 的 FBX 由 Blender 实测往返：1 rig、148 bones、3 skinned parts、31211 faces、41 morphs、17 slots；图形入口将角色与木质遮挡、陶瓷道具放到同一相机，三机位对照。 | Unity FBX 导入/运行、审美评审、V10；合成画面仍 blocked |

未安装或连接获授权的 Unity 图形运行环境，故只有前置工具测试和 Blender 证据。最下一步是一次实际的 Unity 运行，把失败结果按 H01/H02/H03 回写并修复，不另以软件 WebGL 或静态断言模拟 Unity 通过。

本轮没有更改 master、Unity 正式工程设置、Rust 运行时、PBR 或许可证。模型不提交仓库。精确 Unity 版本、图形 API、包锁、日志、参考帧及差异仍应由真实运行填入。
