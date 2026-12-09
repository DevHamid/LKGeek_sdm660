# Wayne Kernel — Progress Log

Plain-English updates on what changed, why, and what to expect. No jargon
required. For the full technical detail, see `README.md`.

---

## 2026-12-09 — Memory-management refresh (v9)

**What's new**
- The way the phone decides which memory to keep and which to reclaim was
  updated to a newer version (called "v9").
- Three small corrections were added on top of it, found by reviewing the code
  line by line before flashing anything.

**Why**
- An earlier build had an occasional stutter that was never fully explained.
  This refresh is the attempt to fix it properly instead of hiding it.

**Status**
- Built successfully in the cloud.
- Flashed and tested for one boot cycle: **the old stutter did not appear.**
- That is one good run, not a guarantee. If it comes back, we know exactly
  which three corrections to look at.

**What you should notice**
- Nothing dramatic. If the stutter you may have seen before is gone, this is
  the build that did it.

**Rollback**
- Keep your previous ZIP. If anything feels worse, flash it back and tell me.

---

## Feature inventory — what is already in the kernel

Many features people ask about are **already integrated**, not missing:

| Area | Features |
|---|---|
| Scheduling | BORE 7.0.0, REFLEX 0.4.0, a partial Cambyses load-balancer tweak |
| Memory | MGLRU (v9 on this branch), re-swappiness, Le9uo protection, kcompressd, ZRAM-IR 1.3 |
| Storage | ADIOS 3.3.0 (default), LZ4 for ZRAM |
| Root & privacy | KernelSU (BakaSU), SUSFS 2.4.0, NoMount, Re-Kernel, Baseband-guard |
| Networking | BBRv3 (default), WireGuard, ARM64 BPF JIT fixes |
| Compatibility | NTSYNC |

**Honest gaps** (in the kernel but switched off, or not fully working):
- **Droidspaces** — the container features are partly enabled, but two required
  settings are off. Fully enabling them may interfere with the root-hiding
  (SUSFS), so this is deliberately on hold.
- **ZSTD for ZRAM** — the code is present but switched off; LZ4 is the default.
- **Cambyses** — only one of its two pieces is in. The missing piece measured no
  real-world benefit upstream, so it is a low priority.

---

## What's being considered next

These are **assessments only** — nothing is pushed or built yet.

| Candidate | Verdict |
|---|---|
| ZSTD for ZRAM | Worth doing. Cheap, isolated, one setting. |
| Cambyses parity (small) | Optional. Small and low-risk, separate branch. |
| VPN-hide | Possible but large. Touches many networking files. Own branch, own build. |
| Droidspaces full enable | On hold. Conflicts with root-hiding. |
| Newer re-swappiness / Le9uo / preload-ng | Under investigation. |
