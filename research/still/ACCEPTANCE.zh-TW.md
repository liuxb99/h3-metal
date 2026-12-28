# R0 L5：Mac Metal / Android HTP 原生一幀圖像准入（2026-12-28）

**SOURCE ONLY / NOT_RUN / HOLD。** 此研究分支自 78b5c57d9b4a9995af10eaff640fa6c46616f128 建立；不改 h3_generate、CLI/serve、現行 video defaults、模型、服務、Android APK。原生 still 訊息須為 HOLD；純幾何通過不等於 backend capability。未執行編譯、測試、推理或下載。既有剪輯與 ONE bridge 候選不動。

## 真源證據及界線

- [h3-metal 78b5c57d h3.c](https://github.com/liuxb99/h3-metal/blob/78b5c57d9b4a9995af10eaff640fa6c46616f128/h3.c) blob 8f6c887e：L519–527 容量至少32且倍數32、1344×768像素上限；L547 <5 拒絕，L911 <22 路徑拒絕。L1704–1718 音訊分配/噪聲，L1760–1766 audio VAE，L1781–1816 cached reader，L1853–1900 callback/FFmpeg/回執需要分支。不能以 22f 影片首幀冒充獨立 still。
- h3_host.c 82f20338 L15–38：1 目前 align→5、latent T2、音訊非零；L330 layout 拒絕 frame<5。h3_dit.c 6604785a L1262/1266、2993–3006、3412–3429、3489–3527：零音訊 row 指標、malloc(0)、head/map/sampler 有既有假設，必須實際 source audit 每個入口、不得以假音訊列繞過。h3_video_vae.c b9119841 L21–23 Metal 常數 chunk7、offset3；L965/1095/1119 cached 需 T≥7；L1344–1374 非 cache 亦不允許 T1，T2/5幀僅診斷且一 spatial tile。
- [TELA a4505ac8 geometry.cpp](https://github.com/liuxb99/tela/blob/a4505ac8750b4db89b52a2adb906fae63c481898/native/src/engine/geometry.cpp) f0709b3f L93–125：frames1→T1/audio0；engine.cpp f11c15b4 L697–700 clear audio。codecs.cpp 56aec6af L642–666：若獨立 2D image VAE 存在才用，否則 video VAE。真正有價值的低依賴路線為 [decode.cpp](https://github.com/liuxb99/tela/blob/a4505ac8750b4db89b52a2adb906fae63c481898/native/src/models/vae/video/decode.cpp) 6714abce L241–244、998、1047：T1 still 使用 **5** 重覆 latent token（非 Metal 現行 7），保留 pre-padding index3、只輸出1 RGB frame；decode_patch.cu 85e899e2 L346 source temporal index clamp 至最後合法 token。需 Metal 專屬等價 5-token VAE 工作規格、position/RoPE/attention/patch projection/tiling/denorm檢核，不能直接沿用 7-token video path。2D VAE image_vae.cu bd70cc47 L604–615 匹配獨立 tensor 形狀，不能將既有 3D VAE 權重冒充。
- [Android ai-phoneworker 5aed31f](https://github.com/liuxb99/ai-phoneworker/tree/5aed31fff216d81909d16aa01068160fd45fd676/android/app/src/main/cpp/h3) h3_engine.cpp f4a52445 L1037–1073：32 multiple、17k+5 幀、t2v/i2v only；L236 既有 HTP0 模組 device spec、L745–779 acquire runtime 拒絕機制。h3_abi.h a912c3ba L161–177 雖有 generate(image) 及 generate_video ABI，selfbuilt/dit_engine_wrapper.cpp 47507324 L215 generic generate_image，不能當 H3 still HTP proof。h3_tela.cpp bd6e113e 的 CPU port 輸入 frames ≥1 及 first-image 拒絕並非 HTP still 支援。必須先在既有 native 模型 family/pack 確認 HTP T1 與零音訊圖／tensor spec、引擎能力與裝置 lease，沒有 exact graph/weights 則 HOLD；不 fallback 到 CPU 冒充 HTP。
- 權重：存在的 video VAE 配套可作後續驗證候選，**未核本機/手機原件 SHA、tensor shape、T1 語義，不宣稱已具備**。獨立 image VAE 名稱可在 TELA tests/cpu/vae_image.cpp 4bbde38c / tests/l1/vae_image_decode.cpp c897af97 查得，但不代表任何裝置已下載。不得下載模型、用第三方權重或把視頻編碼器當圖像 decoder。
- 授權：Metal LICENSE MIT blob 67c2cdbb；TELA LICENSE 2abfbe86 為 Sfumato Source-Available Community License v1.0，並非 MIT/Apache，商業限制與衍生/再散布同授權明文。這批只獨立撰寫幾何 contract 與測試，沒有 CUDA 源碼搬入；未來實際重用 TELA 源碼前須審授權適用與來源原件/權重授權，不能宣稱 MIT 再授權。

## 已交純 contract / 要求下一步

`h3_still_contract.h` 無 runtime callback、模型或裝置；顯式1f、audio=0、單路文字需求最小範圍（reference、guide、anchors、hidden resize 全拒絕，待真正驗後另擴），舊尺寸限制沿用。T1×24×H/16×W/16，1344×768 → 24×1×48×84 = 96,768 floats, RGB 3,096,576B。512×288 → 13,824 floats / RGB 442,368B。參考 pad5/index3 只屬 TELA reference 語義，不聲稱 Metal/HTP 實作。錯誤空輸出，runtime_available 永0。無 Makefile/CLI hook。測試 `h3_still_contract_test.c` **NOT_RUN**：正 geometry、0/2/5/22/124及音訊/refs/guide/rescale/invalid/null 拒絕。

後續按 gate 串行：
1. 真源固定層：先核 actual model checkpoint manifests、tensor shapes、native weights SHA 及 Video-only/Audio-head 可分離能力；保持 Mac oMLX/Hermes/Director/RDC/Tailscale，Android 不 root、不裝、不擅停。
2. Geometry/T1 text-only layout（包括沒有音訊 target row、negative unsupported combinations）、exact relative positions；原始22/124幀 source hashes、layout、RNG、request defaults 逐項不退。純測試先綠而非推理。
3. DiT/零音訊：cache key 含 modality、T/H/W、decoder type、weights source；condition/audio_target 零長路徑完全 bypass audio weights/gpu allocations/head/scheduler/emit，保留 video unchanged。小 synthetic tensors oracle 比較實際 prefill/velocity/step，拒非有限與 shape 漂移。Native actual model 推理須另准入。
4. VAE：獨立 T1→5 padding 及 keep index3 前提是 exact native compiled operator 可證，覆蓋 multi-tile、constant/ramp/seed-fixed latent、denorm/patch order、1/0 output/zero audio。跨 CUDA/Metal 對照同一合法原始 latent、同 codec/weights（不比較不同權重），數值與畫質容差預先定義。不能拿22f視頻裁一幀作通過。
5. 一幀 output: 明確 new PNG 路徑，固定尺寸 RGB8 全解碼、一次 callback 0/1、audio sample count0、source/engine/weights/seed/steps/latent/output SHA、資源/取消/no-clobber/無殘留；禁止假透明，Alpha QA 留給 ONE 授權後處理。Android 同樣 gate 且守現有 HTP lease/記憶體/resource status，不回退、不安裝。真機藝術評審單獨。
6. 原生實機前所有 capability HOLD，No new default promotion，舊video22/124f回歸、protected resident services、Director admission、獨立L6驗收後才允下一階段。
