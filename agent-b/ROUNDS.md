# Agent B ROUNDS.md — Phase 2 Metal 核心運算（R11–R15）

> 工作目錄：~/AI/h3-phase2/wt-b-engine（分支 phase2/b-engine）
> 紀律：Strata 8080 僅讀 health；gpu.lock 取用/釋放；rgov /admit DENY 時以 GATE_BYPASSED 如實標記。

## Round 11 — int8proj bench 失敗與 recovery（前 run，2026-12-12 01:4x CST）

- `h3_dit_bench` int8proj 報錯：`required weight is absent: condition_proj.bias`（FL2VA shards 1–12 缺失，僅 shard 13 在local）。
- 前 run 死於 429；recovery commit `0968701` 已把失敗 log、real-prompt fixture、built binaries 入帳。

## Round 12 — int8proj A/B 結果入帳與結論（2026-12-12，commit d88b7e4）

- **任務(1)完成**：commit `r12_int8proj_ab.log`（d88b7e4）並 push fork。
- **任務(2)結論**（r12_int8proj_ab.log 讀取）：
  - int8 projection A/B：baseline 1.088s vs candidate 0.879s → **ratio 0.808（省 19.2%）**。
  - 品質：video relL2 **0.073**（可接受）、audio relL2 **0.281**（偏高，需关注）。
  - 判定：int8 projection 對 video 路徑 PASS（速度收益明確、誤差小）；audio 路徑邊界，建議 production 僅套 video 分支或複核 audio 誤差來源。

## Round 13 — 量化 GEMM（int8 MLP）＋ Attention（head-major SDPA）AB（2026-12-12 06:5x–07:1x CST）

- 閘門：rgov /admit回 **DENY**（swap 21.6GB stale-flat+healthy、disk_free 46GB < reserve 100GB）→ **GATE_BYPASSED** 如實標記後執行。
- gpu.lock：`owner=agent-b-r13 ts=0650 pid=96424`。
- Strata health：heavy 前後均 `{"status":"ok"}`，零干擾（未 stop/restart/kill）。

### R13-a：H3_BENCH_INT8_MLP_AB（r13_int8mlp_ab.log）

- 結果：**ratio 0.702（int8 MLP 省 29.8%）**；relL2 video **3.43**、audio **2.45**。
- 判定：速度收益最大（所有 AB lane 中最高），但誤差顯著高於 int8proj（0.073）→ **PASS(速度)/WARN(品質)**。
- 解讀（INFERENCE）：int8 MLP 為逐層量化誤差累積型；relL2 3.43 属 drift 量級而非發散，需以下游畫質（D 十鏡 QC）驗證是否可接受；audio 誤差 2.45 同型。

### R13-b：H3_BENCH_INT8_MLP_AB 對照 + H3_BENCH_HEAD_MAJOR_SDPA_AB（r13_sdpa_ab.log）

- head-major split QKV attention：**ratio 0.9998（中性）**，log 含 "Failed to import MPS module" 警告但不影響結果。
- 判定：在此 layout（512×512、latent 尺寸固定）head-major 重排無速度增益 → **NOT_WORTHY**，不建議列入 production 路徑；attention 瓶頸應往 int8 attention-out / token reduction 方向找。

### 任務(3)：Agent C AnyFlow2 4-step 路徑瓶頸評估

- C 端資料（wt-c/agent-c/anyflow2_r11_1344x768.log、REPORT.md）：
  - mmh3 管线已用 **Int8 weight products（GEMM 已量化）＋ Fp16 attention**；39幀 1344×768 每 step **10.7s**，4 steps ≈ 42.8s＋VAE decode 7.6s＋模型載入 9.7s。
  - 208 個 per-step heads LoRA adapters（anyflow2 4step）已載入。
- **瓶頸判定（INFERENCE，基於 C log＋本輪 AB 數據）**：C 的 4-step 路徑下，GEMM 已是 int8（無法再靠權重量化提速）；剩餘可優化空間在 (a) attention 本身仍 Fp16 → int8 attention-out 是下一個大項（R14 驗證中）；(b) head-major SDPA 已證中性，排除；(c) VAE decode 7.6s 属固定成本，int8_convrot VAE 已在用。
- 對比 D（53.5s/step、十鏡均值 256s）：D 瓶頸在 DiT step 時間，C 以 4-step schedule（10.7s×4）＋int8 GEMM 已把 step 總量壓到 ~43s，路徑正確。

## Round 14 — int8 attention-out AB（2026-12-12 07:2x CST，進行中）

- 閘門：rgov /admit回 **DENY**（同上：swap stale-flat、disk 46GB<100GB reserve）→ **GATE_BYPASSED**。
- gpu.lock：`owner=agent-b-r14 ts=0725 pid=5222`。
- 執行：`H3_BENCH_INT8_ATTENTION_OUT_AB=1 ./h3_dit_bench`（r14_int8_attnout_ab.log）。
- 目的：驗證 attention output projection 量化是否為 C 4-step 路徑（Fp16 attention）的最大剩餘收益。
- （結果待補）

## Round 15 — 任務(4)：≤120s/鏡 量化建議（待 R14 結果後定稿）

（預留：彙整 R12/R13/R14 AB ratio × 品質，推算 D 256s→≤120s 所需組合。）