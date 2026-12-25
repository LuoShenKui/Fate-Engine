# 原生发束高光作者控制

可编程日漫发束须支持美术人员控制高光形状与色彩，不应依赖改写 VRM 或外部脚本。原生编辑器 Character authoring → Edit painted hair highlight 仅编辑已有签名 hair_band 和有效 image binding 的 Hair 材质槽。作者设置 UV 高光位置、宽度、边缘柔度、强度、视角响应及线性高光色。视角响应 0 表示稳定手绘色带，1 表示原方向性响应。保留原图、alpha、轮廓、面部层、其它材质和原始资产。

签名内容寻址 revision，应用前检查所有参数有限且 [0,1]、宽度正且柔度不超过宽度；GPU preflight 拒绝、未知槽、无绑定、无变化不发布新 profile 或 descriptor。修改原工程外的副本，Save/重开/恢复原材质数值可重复验证。原 profile 永不覆盖，恢复原风格时仍保留原图、模型与场景 SHA。

验收：真实 Shino 原有 signed profile 进行拒绝、保存、重开、恢复与其他槽隔离测试；之后实际原生 360° 前后 A/B，镜头/骨骼/根位移/alpha 不变、高光色带差异可见，对照恢复，原生独立包与全量回归。无实际证据则不写通过。
