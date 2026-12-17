# Wayne Kernel — Progress (plain language)

This is the human-readable progress log. The technical details live in
`README.md` and the audit bundle. Newest first.

## 2026-12-17 — One setting was never actually tested

**Where we are.** The hang (restart -> stuck on the Xiaomi logo) is still there.
pstore still cannot capture it: the recovery we use runs its own kernel
(OrangeFox/Miku) which has no pstore/ramoops driver, and every way out of the logo
hang is a hard power cut that wipes the crash memory.

**What we found today.** We compared the exact kernel settings (`.config`) of the
one build that booted clean (memory accounting off) with the one that hung
(memory accounting on). Only five settings differ — and one of them, **cgroup
writeback**, is forced on whenever memory accounting is on and has no switch in
the settings file. So the earlier "memory accounting" test really changed two
things at once, and writeback was never tested on its own.

**New build.** `debug/reboot-memcg-nowb-e12` (run 49968147467): full memory
accounting on, cgroup writeback off — one difference only.

**What it tells us.**
- Boots clean over repeated restarts -> the bug is in **cgroup writeback**
  teardown and we fix that (smaller, safer target).
- Still hangs -> writeback is innocent; what remains is the core
  memory-accounting code, and we keep narrowing there.

**How to test.** Flash the zip in recovery (it only replaces the boot image; your
data is untouched), use the phone normally, then do normal restarts
(Power -> Restart). Report boot or hang.

## 2026-12-10 — Reboot hang: candidate fix found and verified

**What was wrong.** For a long time, restarting the phone normally (Power →
Restart) would sometimes hang forever on the Xiaomi logo. The only way out was to
force a shutdown, go into recovery, and reboot from there. A cold start was always
fine, and the problem did not happen every single time — which is exactly what made
it hard to track down.

**How we found it.** We built a series of test kernels. Each one changed **only one
setting** compared with the normal build, so any difference in behavior pointed
straight at that setting.

| Test | What changed | Restart result |
|---|---|---|
| A | Turn memory-group accounting off | ✅ restarts normally |
| B | Keep accounting, turn off swap accounting | ❌ still hangs |
| C | Keep accounting, add the fix | ✅ restarts normally (3 of 3) |

Test A proves the problem lives inside memory-group accounting. Test B proves it is
**not** the swap part of it. Test C shows the fix works.

**The fix.** When Android removes a memory group (which happens a lot during a
restart, as apps are shut down), the kernel kept a little left-over bookkeeping for
that group on each processor. During a restart that leftover state could get in the
way. The fix tells the kernel to clean up that per-processor bookkeeping when a
memory group is removed. It is a 7-line change in one file (`mm/memcontrol.c`).

**How sure are we?** Confident enough to use it, but not calling it "solved" yet.

- The fix is **best-effort**: on busy processors the cleanup can be skipped if
  another cleanup is already running.
- It does **not** introduce a crash risk (we checked the reference handling).
- A code review ranked it the most likely cause but also said **nothing proves it
  is the exact line where the phone stalls** — we have no log captured from a hang.
- Three clean restarts is a good sign, not proof. A real phone can go days between
  hangs.

**What we need from you.** Use this build normally and restart it the normal way
over the next few days. Target: **10+ normal restarts with no logo hang.** If it
ever hangs again, tell us — that would rule this fix out and send us to the next
suspect (the reclaim code in `mm/vmscan.c`).

**Where to get it.** Branch `debug/memcg-stock-drain`, built through GitHub
Actions. It also carries the le9uo default-on and ZSTD defaults plus the
force-warm-reboot device-tree change and VXLAN updates.

**Not included.** We deliberately did **not** replace the whole memory-accounting
file with the newest upstream version. That file is written for a much newer kernel
and would not build or run correctly here. Instead we will backport individual
upstream fixes one at a time (see below).

## Next up — planned

**Targeted upstream memory-accounting backport.** Instead of a risky wholesale
replacement, we will:

1. List real upstream fixes since kernel 4.19 for hangs, use-after-free bugs and
   accounting errors.
2. Keep only the ones that matter for this tree's memory-reclaim setup.
3. Apply them as small, separate patches — one per build — so each can be tested
   on its own.
4. Document exactly what changed and why.

A full rewrite is possible later, but only after the reboot fix has been soaked and
the small backports are stable.

## Notes for future readers

- Normal restarts are the real test. A successful build only means it compiled.
- `CONFIG_MEMCG_KMEM` stays off — turning it on causes an early-boot hang on this
  tree.
- Everything above was built on GitHub Actions; nothing was compiled locally.
- The feature line `feat/le9uo-switch-zstd` was deliberately left untouched while
  this fix is still experimental. It moves to the feature line only after the soak.
