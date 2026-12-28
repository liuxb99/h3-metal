# Mac H3 同程序驗收器：native counters 與 RGB 對照（2026-12-28）

- 程式 frozen e28f44181ea04038feada94879e285e04a5f2dbf，L6 independent scoped SOURCE_ACCEPT。本次**未**實際生成影像/影片、未啟動模型、未啟動GPU、不變更任何正式服務。既有 Mac host compile PASS 仍只對 91ab2c5e（2dbaaa29 原紀錄），新版尚未 Apple 重新連結。
- 三個 macro 必須一致套到所有實驗 TU 包含 Obj-C：H3_EXPERIMENTAL_STILL_TASK_LOAN、H3_EXPERIMENTAL_STILL_VAE5、H3_EXPERIMENTAL_STILL_RESIDENT_ROUTE。default 無 trace。Trace 的計數為 native 程式實際進入 store、header、host payload、GPU file load/refresh、core load、resident decoder load、GPU create、file open、pread、named materialize 的 **attempts**，不是 OS physical disk bytes；mmap 以 GPU file load/open counter 表示，不聲稱實際 page-in 數。DiT/VAE 原生 load serial+owner/store/GPU/core sentinel+idle 檢查，當次 one context；不可用程式外地址或身份聲明代替。
- 512×288 22/1/22，seed42、2 steps 技術控制、全50層、tile256、禁止其他 H3_* env Override，不依靠 FNV。原生 video callback 兩份各9,732,096B，逐 frame memcmp，still.rgb 442,368B，獨立 PNG 解碼需再與 still.rgb 一致，外部 SHA/尺寸獨立核對。實際 before/after sample rate 需要正值一致，fps24；still fps0/sample_rate0；PCM/MP4 沒有輸出或驗證（其 audio decoder 可能每次 video 重新載入）。第一次 video native core/video decoder 各一次，cancel/still/collision 全11 counters delta0，第二次 video core/decoder delta0；其餘 audio counters 可增加，不稱全部模型一次載入。cancel 是 before-loan phase（不是 post-dispatch latency），collision 不多 callback，文件逐byte一致，terminal idle。
- 未實際建立 Director lease/機器同時工作負載安全驗收；Mac transport disconnected/reconnecting，沒有重新連線迴圈。GPU 任務仍 HOLD。

## Cloud CPU 實測
isolated `/workspace/scratch/bab1476dd5ce/mac-h3-trace-cpu.M18reJWo`，MemAvailable 9,523,452KiB swap0，現有 GCC，沒有模型。完整逐file Git blob 重算。C11/gnu11 -O0 -Wall -Wextra -Werror；自製一個4-byte U8 tensor（非模型），獨立預期 header+open+pread =1/1/2, payload+open+pread=1/1/1，其他 counters0，原 bytes cmp，實測 rc0。
- test binary 955ee0ab42881fb5b643789d3156e41c25b6caa207dd8861be0a7d7f88d3a511
- tiny synthetic file b5dce7fa62d3b94e816ec4f09c595a1b95945323b875a768b75b5e1990d30977
- h3_safetensors.c db2ca7d334aa1c8f76eb123b9f842da8a6fc6f1688525a847df613c780f46b84
- trace test 889a0e3ba688a02422c7cb7ef0d9bed618fc8645a2c2f99967339556514cc7fb
- harness 2a7ae16977841cab076c0f91cf1627f5f9c7abc20b752b1bbad966ae80d03096
- harness strict triple-macro C syntax PASS; safetensors default syntax PASS. DiT 80196f52eea2e08cfde071ff71582b2cc0a8768c、VAE 3e36e392d88e9ef37d65c5ec56ed3df5aa42512f、weights 2f57202f7a8a1b78dc63e29bf8788e14aafe876a 六個 default/triple C translation syntax tests 全 PASS。
- Obj-C/Apple Metal 新 trace 未重編，Apple runtime 和實際 weights/GPU counters NOT_VERIFIED。
