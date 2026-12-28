# L5 R1 前置：獨立 still DiT + VAE dispatch 契約（2026-12-28）

基準程式 78b5c57d9b4a9995af10eaff640fa6c46616f128；前置 contract exact 6be2ff097dbfb82822482a75f896a5d87054ed86。**不是已支援的 Mac/Android native still。** 本文件不接任何 CLI、服務、推理、模型或現有影片入口；不指定新權重或下載。每個實作下階段須經 L6 source review 與主控資源准入。

## G0：獨立 CPU contract 實測

Cloud 隔離工作目錄，已讀到 MemAvailable 9,607,172 kB、SwapTotal 0、可用磁碟約18GiB，既有 Debian GCC 14.2.0-19。用 Git connector exact 6be2ff09 兩個 source blob 4649b4f8e12e49eab4ec5ad2738cf4324e704ed8 / a50853e4d471b76a96723b3e496247c1146a77ef，實際 Git hash-object 一致。執行（不依賴 GPU、模型或使用者裝置）：

    /usr/bin/timeout --foreground 10s /usr/bin/cc -std=c11 -O0 -Wall -Wextra -Werror -pedantic h3_still_contract_test.c -o h3_still_test
    /usr/bin/timeout --foreground 10s ./h3_still_test

實際 rc0 / stdout: pure still geometry contract only; runtime NOT_VERIFIED。source 原始 SHA256 前後相同：header b18dded8c7b1de999309cc069a27c38a502d229974dd40f7c672393218ff0f24；test a5df07590bb0fec101a51a3e8591f32d62e1ea0886a4bcab0f3e435f7f233e26；CPU ELF 3a584660810b222f08a8007354a1e0fe5c732667736a13708eab6a30b673632b。不宣稱編譯 Metal/Android native engine。

## G1：DiT one-frame layout，不以零列假音訊填充

來源 h3_host.c82f20338：L242–278 frame grid Hlatent/2×Wlatent/2；L305–321 time-major video positions；L324–475 text→reference→audio→target 的順序，現有 frames<5 拒絕需另入口，T=1 不可改原 h3_temporal() alignment。h3_dit.c6604785a L15–27 exact constants: text 5120, hidden5376, head56×128=7168, FFN14336, video channels24 / patch96, audio32×2 streams. 一幀 request 初期只 text-only：
- shape [24,1,H/16,W/16] plain packed f32; D=(H/32)(W/32). 1344×768: D=1008, video patch96→96,768元素；512×288 D=144→13,824。text token length N 由既有 tokenizer 實際結果。
- 單一 video target segment [N,N+D)，text [0,N)，sequence N+D；不存在任何 audio condition/target/reference segment；layout audio_t/audio_total_rows/audio_target_rows=0。video position 走既有 frame grid（t cursor=N），標記 image modality 必須與真 checkpoint training/tag style 對照，不自行假設 prompt token 或音訊權重可刪；若 existing video checkpoint 的 T1/no-audio 訓練行為未證，HOLD。視頻 alignment、時間 rescale、seed/RNG 皆沿原 API 不動。
- 既有 layout 檢查 L540–572 已允許 audio_target_segments0 與零列，但以下仍不合：row maps L1249–1304 malloc(0)＋tensor_from_u32(0)；weight loading L1652–1706 同時要求 audio patch/final weights，不能宣稱無音訊就不需共同模型內含音訊權重；activation L1709+ unconditionally allocates zero-size GPU buffers；projection L2613–2702 fused / separate / offset branches；final L2863–2936 三條 AdaLN / BF16/F32 heads；L2993–3048 CPU forward pack/unpack、L3263–3401 GPU sampler residual/reuse、L3412–3582 Euler forward/cpu/gpu、L3100+ debug dump，cache/move/free/reset 必須逐點 audit。既有 schedule 共同 modulation/shared weight 並非獨立音訊；只有確認無 target/dedicated audio path 才 skip，不刪 shared embeddings/weights。
- 建議獨立 still mode context/entry，清楚 flag 不由環境變數 H3_NO_AUDIO_DIT 暗示，若無完全新 route 則先回 BLOCKED。所有 zero-sized audio 指標允許 NULL 且不讀寫、不 launch GPU、不要求 audio callback；不得以 malloc(1)／fake audio row 掩蓋。首驗固定 native full step、禁 speculative/reuse/preview/fast distillation 等未驗變化，通過後再逐一 A/B。
- 測試：N=1/33、32×32 和 1344×768 的 row counts；mock GPU instrumentation abs audio allocations/rows/ops=0；同一真源 payload 兩個 shape、text hash、row tag/position/rotary、論證每步 finite、T1 velocity count exact；negative malformed modality/audio/control/anchor/shape/seed/resource/cancel; old video 22/124 request layout and output hashes against exact baseline (不得改標準)。

## G2：獨立 5-token VAE still 解碼，不用當前 7-token cache 冒充

本程式 Metal h3_video_vae.c b9119841 原生 MIT，L21–33 C24, 7-token chunk, 36 layers, hidden2048, 32×64, FFN8192, 4 registers+1 suffix, output3072。L385–410 prepare_input 寫 row-major [7,Htile,Wtile,24]、source_t clamp；L413–457 temporal RoPE denominator 固定7；L462–498 F32/BF16 activation、L600–637 post-quant/embed/register/blocks/proj；L706–765 raw output indexing；L860–885 tile extraction 直接讀 tile_t（不可錯讀 T1 buffer）；L958–1019 resident cached decoder 拒 T<7 且 tile extraction chunk7。L1064–1068/1226–1229/1359–1362 shape 固定7。這些都不能直接把參數 frame=1 當作解碼支援。

獨立 still backend 建議使用已存在 MIT Metal ViT3D 共同 tensor ops，單獨 5-token context，保留 video 的 7 不改：
1. input only [24,1,Hlat,Wlat]；每個 spatial tile 按既有 native tiler 邊界取 T1，5 個 t 皆取 source_t0。依既有 Metal `load_latent_normalization` exact checkpoint mean/deviation，row order t,y,x,C；不能將五份 pad noise 誤當5次生成，仍只有 T1 latent and one output. 確認全 finite 與 source immutable。
2. P=5×tile_h_lat×tile_w_lat, S=P+5；post [P,24], embed [P,2048], hidden [S,2048], suffix寄存器最後5，RoPE cos/sin [S,24]；前 P 的 time coordinate 為 2(t+0.5)/5−1（[-.8,-.4,0,.4,.8]），三軸8 frequencies each，theta100；suffix identity。使用現有 Metal source 的計算式但參數不同，須與原始 checkpoint/actual TELA native oracle 對照；5 路形狀現存 Metal 7 路權重數學相容性尚 NV。36 layers 仍按真權重、QKV [S,6144]，FFN[S,16384] 和 activation[S,8192]，head proj [S,3072]。原 video cache key 獨立，still includes actual T1/pad5/tile shape/decoder/weights SHA；不可重用相同 t7 context。
3. output normalized projected row: RGB pre-padding index3 → temporal patch0 / subtime3；token row=(y/16)*tile_w_lat+x/16；projection column=((c*4+3)*16+(y%16))*16+(x%16)，RGB 後用現有 Metal mean/deviation/clamp、f32→u8 accurate。同一 tile 每幀-only，按既有 native tile stitch exact overlap weights，沒有跨時序 stitch/第二時間 chunk。從實際 projection 直接選 1 frame，不生成 MP4/擷取首幀。ROI/unpack index0→pre-padding+3 不可偏移重加。原 caller raw shape/receipt includes output frame_count1, actual decoded image dims, no audio and feature not-yet-available.
4. 256×256 tile latent16² → P1280,S1285；現有 L464–476 activation 矩陣 F32 邏輯 payload 257,986,560 B、RoPE 246,720 B、pad24 rows122,880 B、projection15,790,080 B（activation 已含 proj，不相加）。全 1344×768 latent84×48 → P20160,S20165；同公式約4,049,090,560 B 僅 activation，另有工作空間、權重、allocator；不是 measured RSS 且應採 bounded tile，不能據此放寬 Director。
5. CPU synthetic harness future: distinct channel/xy ramp verifies packed index across all 5 replicas, independent 3D formula checks cos/sin and suffix identity, projected values chosen only t0, within3/test exact RGB, wrong t1/within0 red; tile edge/overlap/odd invalid geometry; all zero/audio/cancel/nonfinite/overflow red. GPU exact single tile then multi tile, compare same model/precision/reference latent and same tile/config against actual supported TELA source before subjective review. Witness exact same source, no video capture surrogate; actual image quality separate.
6. TELA source reference as independent behavioral contract: decode.cpp6714abce L241–244,998,1047 and decode_patch.cu85e899e2 L84–108,243–259,346. Both declare exact 5 padding and keep3. TELA license Source-Available Community v1 blob2abfbe86; no CUDA source copied or MIT relicensing. Existing Metal MIT algorithms reused from its own source, specific TELA reuse or distribution needs separate license review.

## G3：Android capability and fallback

Current AI-PhoneWorker 5aed31f native h3_engine.cpp f4a52445: ABI gate, HTP acquire and current video mode 17k+5. The source has generic image generate function, not proven MiniMax H3 T1 path. Keep existing t2v/i2v and worker defaults unchanged, report NOT_VERIFIED/BLOCKED for image route; no root/install/network/stop. Need existing exact authorized HTP graph/provider/weights/ABI support and resource sample, actual T1 zero-audio support with explicit backend and no CPU fallback, distinct image output and rights/hash/checkpoint, four-stage test above. No new model downloads. Preserve existing Mac/Android services. All G1–G3 runtime NOT_RUN.
