# R1a L5 model-free still reference 實測（2026-12-28）

**CPU SYNTHETIC PASS／Metal CUDA/Android HTP native NOT_VERIFIED/HOLD。** Source-only candidate is separate from existing compiled runtime. No model/weights/network downloads, GPU workload, native decoder, output media, device installation or service changes. One isolated research branch, existing video source/main untouched.

- Prior geometry/dispatch design pin 68212ace0910e68a7b1d70bdc999be4e7fef3614; exact new program f6b4435344add21382bda787257553a251e6558e. New source h3_still_reference.h Git blob79deea724c61973389894e1f07f3f0cb83c526e1, h3_still_reference_test.c blob746e0cc03c4b955b2273b6be41a9b06dfd5f6121. Original h3_still_contract.h blob4649b4f8e12e49eab4ec5ad2738cf4324e704ed8 retained.
- `h3_still_tile_plan` exact one latent tile 1..16×1..16, pad5 and suffix5; no image generation. `h3_still_pad_reference` planar [24,1,H,W] to row-major [5,H,W,24], every token uses same original sample; no latent denorm/no stochastic redraw, exact lengths and no overlap; validates finite before writes.
- `h3_still_keep_reference` accepts exact [5*H*W+5,3072] projected floats; selects only time-patch0/within3 into interleaved RGB **raw projection values**, not decoded pixel colors, no image emit/denorm/clamp. The unrelated time cells and suffix are not copied; finite preflight entire source, invalid calls do not write output. Source arrays untouched. Caller owns valid readable/writable buffer bounds; not a general untrusted pointer verifier.
- `h3_still_dispatch_reference` explicit video is DELEGATE_VIDEO (doesn't validate/execute or alter prior video path). Explicit still with actual request1/audio0/text-only + bounded 1..4096 **research fixture** text tokens, verified exact T1 D from H/32,W/32 gives HOLD shape, no audio rows/pointer and runtime_available=false. Any audio target/condition/buffer or frame mismatch rejects. Existing video request defaults/limits remain unchanged; this research text cap not an engine behavior change.
- Source and tests independently written, no TELA CUDA code copied. Numerical layout references existing MIT h3-metal actual projection [C,4,16,16], pre-padding index3 and native24C, and observed TELA five-token still reference behavior. Sfumato Source-Available Community v1.0 license and third-party checkpoint licenses remain applicable to any reuse.

Actual tiny Cloud CPU: available 9,607,224 kB, SwapTotal 0, 18GiB disk. GCC14.2.0-19. Exact Git bytes verified with git hash-object before compile. Actual commands:

    /usr/bin/timeout --foreground 10s /usr/bin/cc -std=c11 -O0 -Wall -Wextra -Werror -pedantic h3_still_reference_test.c -o h3_still_reference_test
    /usr/bin/timeout --foreground 10s ./h3_still_reference_test

Exit0 / output `still reference pad/keep and route contract only; GPU/native NOT_VERIFIED`. Raw SHA256 before and after unchanged:
- h3_still_contract.h b18dded8c7b1de999309cc069a27c38a502d229974dd40f7c672393218ff0f24
- h3_still_reference.h e420956d3524361ef0f27ea452c9be84bc5d075bcfda6cde8d4b56222a6120c0
- h3_still_reference_test.c def732596b45a02a52bc378ccad86951a2e58424ca2104edeb486753b91c77a3
- actual ephemeral CPU ELF 4317341af31be966050b3e3332d005f506249ae6f9043367ae0c0b895a829be6

2×3 tile: 144 input, 720 pad values exact, 35 projected rows and 107520 source floats, every 4,608 selected RGB projection value independently checked (ramp + literal corners); 16×16 shape 1280+5 rows, no large model allocations. Nonfinite/alias/invalid T2/T7/zero/INT_MAX/SIZE_MAX/short buffers reject; no write. 1344×768 D1008×96=96768, N33→1041, declared audio condition/target/pointer and stale frames reject; explicit video22/124 delegated only. No test claims actual video byte regression; old behavior source untouched/no hookup. Existing full native G1/G2 from DECODE-DIT-CONTRACT.zh-TW.md still pending (zero-audio actual device ops, exact weights, RoPE, denorm/unpatchify, tiled seam, GPU scheduling, user actual output and original video golden). Android HTP still unavailable without actual existing graph/provider proof. L6 independent review before any integration.
