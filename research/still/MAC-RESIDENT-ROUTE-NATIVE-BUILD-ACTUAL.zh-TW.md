# Mac 同一常駐 H3：單幀 task-level 實作 — 原生編譯驗收（2026-12-28）

**NATIVE_HOST_COMPILE_LINK PASS；GPU/實際影像/同常駐交替 NOT_VERIFIED。** 本輪未啟動 H3、未載入任何權重或 GPU、未改既有服務。來源 91ab2c5e04f7d93cc89f4fe956255c0628668c16；原有 Mac 78b5c57d9b4a9995af10eaff640fa6c46616f128 唯讀。L6 0719122c SOURCE_ACCEPT（明示只實驗同 prompt library）。CLI cold one-shot frames1 仍 BLOCKED。

## 實際來源與編譯
Mac 27.2.1，原有 Apple clang、CLT SDK、Foundation/Metal/MPS/MPSGraph/Accelerate，未安裝或下載任何依賴/模型。GitHub exact source archive network timeout rc1（0B 原件保留），正常本機 git archive 精準 base + connector 獨立 30/30 改動 raw Git blob，再驗整體 103/103 source blob。manifest SHA256 8440c078f7e5eef840e3937a413560a3a0072202b49aaaadad270726a6b1d8b4。各臂隔離獨立 copy；執行 make -j1 all，-std=c11 -O0 -MMD -MP -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion -D_DARWIN_C_SOURCE（ObjC 加 -fobjc-arc），experimental 同時明示 H3_EXPERIMENTAL_STILL_TASK_LOAN / H3_EXPERIMENTAL_STILL_VAE5 / H3_EXPERIMENTAL_STILL_RESIDENT_ROUTE；無 make test、無 binary invocation。原生運算 shader runtime compilation 尚未執行，不能說 GPU shader 已編譯或實測。實際 stage ~/AI/mac-h3-resident-src.J5Ix70bN，原始 round-receipt.json、resource.jsonl、default/experimental-native-build.{stdout,stderr}、supervisor.py。最終讀回 stdout receipt exit0，後續 executor transport disconnected，沒有重跑。

|arm|make rc / seconds / no-live|h3 bytes SHA256|libh3.a bytes SHA256|
|--|--|--|--|
|default|0 / 2.074 / true|750704 5956b4ccf097c2117d3ce38a880f274d90cd9bdc7e579eff316a8dab3a99c926|960360 6d4c1f9d387a5545a3ce78e247386a100101a343fd788f75a268bfb902231d50|
|experimental|0 / 1.654 / true|785584 195d922035ed3e17b21c316f5b711bb3c04e0632703c4a8146797afb9c2e4bd2|999024 6b6cf4d08e88726bf9ddc8f2abda9f536c9838009edc355a10e02b950a37a409|

stdout SHA default 4069384509ee344af753701b72fb31920dfb13a5554560270161e6cc6866a953，experimental f8b0aa6a34af0b854b7ccd9b9f42746d72330f4b2120b234fec1d05221224ef3；stderr c755eda71722b39f9c5b7bed6f3b873c347868c820914d9b2d75d8d30289e1ba / 5878441908492e5dc266f572d76e7e9fca16a3e55b069b487c52ef03297733f6（不是聲稱無警告）。整體監督 COMPLETE 3.795s，source_exact_after true；自有 session groups 28528/28608 正常結束。三次 Free+Inactive61.418625/61.414001/61.407669 GiB，post61.326447；pressure-free 73%，Swapout135291360不增。resource SHA256 62e80f555996b67a2de9397e3c7a569f28398f1415a10005a7f7cf73967d6c7a；supervisor 44301d27e897ceff23f7f6c3fa6082ef7af8879f85080d456a0f6775ae06b4e4。

## PNG model-free CPU 實際驗收（非模型）
雲端独立 scratch mac-h3-still-png.PWYHzosD：C11 gcc -Wall -Wextra -Werror -pedantic -O0；256×128 RGB8 98,304 bytes，兩個 zlib stored blocks，CRC32+zlib independent decode exact row/pixel compare；shape/length invalid controls rejected。source Git blobs d155afc2266fe754fe8a60b4c1f3308273b5214c / 80b05d0c89eee59c52dcc9d18322f3c9b71d5dee，binary SHA2f428e6464c7288685e468f1ad39884b8b2848a8425f61f72f600eb70f605623，PNG SHA5d8dd765e6fa575c115f7007609bc81c8a0aca7fbd91698608fd8783ab9243c8。CPU synthetic only.

## 仍須驗收
同一現存 h3_ctx 完成既有 video→同條件 T1 無音訊 still（真視頻 VAE5）→原 video，精確既有權重及 decoder 身分、load/read counters、GPU fence、memory/resource/current swap、失敗／取消保持 donor、重複 PNG 原件不變，獨立 decode 真影像和 VAE 數值/品質。4GiB Metal device reserve 是 floor 非 OS/Director 安全閘或峰值保證。同步 Metal wait 未證取消延遲上限。有限同 prompt/no references/full50/相同 canvas/≤2048 DiT token；arbitrary prompt 之 refiner/text 重建及 CLI/HTTP resident task wiring 不在此實測。沒有啟用正式程式。
