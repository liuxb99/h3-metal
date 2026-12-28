# 2026-12-28 Mac 真機：trace + 22/1/22 驗收器 native build

**HOST NATIVE BUILD/LINK + CPU synthetic PASS；真模型/GPU 圖影交替 NOT_VERIFIED。** Exact f652be1dc8af0d264b2348321aad5b7997e60dd6（program e28f4418，L6 scoped SOURCE_ACCEPT），舊 91ab2c5e 已實測 native binary/receipt 保持不變。正式預設路徑無 trace：新 default h3 和舊 default h3 byte-identical，750,704 B SHA5956b4ccf097c2117d3ce38a880f274d90cd9bdc7e579eff316a8dab3a99c926。

新隔離 Mac stage ~/AI/mac-h3-trace-native.7pMnqxvs，先前原 source 103 + exact 10 selected updates/additions → 108 Git blobs，逐 Git object SHA 核對，manifest SHAf730103c570b13003ffe6971525433a5d50b28326fe0a68c98bc571552043765。沿前次 own-session/TERM/no-live resource supervisor，make -j1 all -O0，三實驗 flags 適用全部 C/Obj-C TU，既有 Apple clang SDK/frameworks，零下載、零模型/正式程式啟動；另原生連結專用 harness，僅執行自己合成的4-byte tensor trace 與 RGB8 PNG CPU tests。

|phase|rc|actual seconds|group terminal|
|---|---:|---:|---|
|default native build|0|1.660|32277 no-live|
|experimental native build|0|1.664|32341 no-live|
|admitted-trial link-only|0|0.419|32400 no-live|
|trace-test compile|0|0.423|32409 no-live|
|trace-test actual CPU|0|3.355|32420 no-live|
|png-test compile|0|0.428|32444 no-live|
|png-test actual CPU|0|0.427|32454 no-live|

total 8.493s COMPLETE，source_exact_after true，raw receipt SHAaaf30ee7d5222252a17b077fe7b42fe4980462aef0c6a91dd083a27eeb4e70cb；resource SHA324545f44905b05a1e1fb7bc42259830ea4a28e2af7d04a9efdc87c9cef0f5e2；supervisor SHAa07856165d8a58df3d4b296bd6a621aa8847f8525c06bbff58aee92650b6f932。3 start Free+Inactive83.446274/83.433746/83.444016 GiB，post83.208298 GiB，pressure-free90%，Swapout135291360不增。這是 CPU compile admission，**不是** GPU admission 或 actual peak。process inventory sysmond denied、sysctl swap actual occupancy unverified，Director/Muse當前未取得可靠完整證據。不得偷偷開新 H3 或重新載模型。

## Actual file hashes
- default h3 Mach-O arm64 750704B SHA5956b4ccf097c2117d3ce38a880f274d90cd9bdc7e579eff316a8dab3a99c926; libh3.a 960360B SHA9a3f4935d78c47796d54e793d44f4eef21673b970d9c956887f30338ff719103。
- experimental h3 Mach-O arm64 785872B SHA00e2f381813550935180616cef18785f3380dbab7ae4466a9bdb87c36be721cf; libh3.a 1001088B SHA66dd58f78209653de56ad6f9ce3241ea9cbebf81928da6b84be5fca6d22dd105。
- experimental/admitted-trial Mach-O arm64 730064B SHA275914ae2ec8aebd3f9a2f6e705f0179f0a2771d70dc769424d883a950d35473，**link-only 未執行**。
- trace test SHA812ffedadb0a9b3cd5c09744401e0a2a968e72719a14ff39b5aea15db27743f2，合成 tensor SHA b5dce7fa62d3b94e816ec4f09c595a1b95945323b875a768b75b5e1990d30977，實際 stdout exact expected f31ce5212603f298c1afddad8305047736ab02781b37a20728eb12e95a38cd74；Cloud同一合成 tensor byte parity。
- png test SHA f87ee57aecc272413e1a45a5b278057a9f58f1c75f27ac066f5513d9df76adc9，實際 256×128 RGB PNG SHA5d8dd765e6fa575c115f7007609bc81c8a0aca7fbd91698608fd8783ab9243c8；與 Cloud synthetic PNG 完全相同，獨立 zlib/CRC decode 98,304 RGB bytes exact。
- 原舊 experimental binary SHA195d922035ed3e17b21c316f5b711bb3c04e0632703c4a8146797afb9c2e4bd2 readback unchanged。保留先前所有原件。

下一 GPU 開工需現役同程序且可安全承接，或明確授權隔離單次既有模型初次 load，Director真 lease、OS實際 Free+Inactive & swap upper limit、Muse/其他服務與GPU狀態；此版實際22/1/22驗收及 PNG獨立decode、raw/codec/PCM、耗時/峰值仍未做。沒有改正式 defaults，未用假 model/假圖驗收。
