# H05 · 原房间加载 CC0 角色的实机候选

源 `0b708fb898480937d024b331f2985191bf4110cf` 加 `Fate-H05.patch`，Unity 6000.4.2f1 / URP 17.4.0 / M4 Metal。条件为实机候选证据，分支提交后的干净复跑另计。

- 源码、Unity 编译和功能：角色配置与原白盒分组均 18/18 Edit Mode。正常 Play Mode 读取可选 `recipe.params.actor_visual_id`，同一角色实体挂接已校验的 CC0 Shino 视觉，保留胶囊碰撞；3 个蒙皮网格、17 个材质槽、同资产纹理。旧配方未选角色则仍为胶囊视觉。
- A → B → A 变化：主机位 2716 像素、侧机位 28235、角色机位 130171（角色区 58800），三个机位的 A2 均等于 A。保留 H04 白盒对照；原道具在注入抛出状态后两轨均第 4 帧命中，位置速度一致。
- 视觉：功能对照可以辨认出画风切换；原 Standard 脸部有明显暗带。此候选仅实测可编程色阶材质，未合入经过正式验收的面影、眼睛、发高光或镜头修形。未验玩家键盘拾取、角色动态交互、正式构建或 V01–V10 美术。Unity QuickSearch 有宿主启动索引异常。
- 证据 `Fate-H05-evidence.zip`，SHA-256 `f12022856f30bb03efedae9073887c9bfa7c15884c137d4dc0c40e9933ad5030`。复测参数：`python3 tools/npr_room/run.py /path/to/Unity /new/output --shino-stage /verified/character/stage`。从经过哈希验证的角色暂存结果读取 CC0 衍生资产；素材不提交到仓库。
