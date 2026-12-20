# TU102 Daily-Driver & Better-Than-Stock Roadmap

> **Personal tracking branch (orphan branch on `nodewright/nvdriver`).**
> This branch shares zero git history with `master` and is **never** meant to be merged into upstream `nvdriver/nvdriver` pull requests. Individual engineering fixes are developed and submitted on clean topic branches off upstream.

## Target Hardware & Daily-Driver Bar

| Component | Spec |
|---|---|
| GPU | GeForce RTX 2080 Ti (TU102 Rev. A, `10de:1e07` / `1462:3715`, 11 GiB GDDR6, 256 MiB non-ReBAR BAR1, PCIe Gen3 ×16, 300 W TDP) |
| Primary display | `3440×1440@75Hz` DisplayPort (SDR, DDC/CI brightness control) |
| Secondary display | `2560×1440@75Hz` DisplayPort (SDR, VRR / Adaptive Sync enabled) |
| OS & kernel | Nobara 44 / Fedora-family Linux `7.3.x` (`CONFIG_X86_KERNEL_IBT=y`, no `CONFIG_MODVERSIONS`) |
| Desktop & userspace | KDE Plasma (KWin Wayland), stock NVIDIA host userspace `620.85.02` |

**Goal:** Run `nvdriver` as the sole daily-driver kernel module on this machine—matching stock reliability across dual-DP Wayland, gaming, video, CUDA, hotplug, and sleep—while surpassing stock `620.85.02` on startup latency, memory bandwidth, concurrency unlocks, and desktop/compute responsiveness.

---

## Phased Checklist

### Phase 0 — Compute, BAR1 & Single-Head Display Bringup
- [x] Turing BAR1 flush & instance-block rebind ([`#1811`](https://github.com/nvdriver/nvdriver/pull/1811), refs [`#771`](https://github.com/nvdriver/nvdriver/issues/771)) — CodeRabbit approved; community-validated on TU117/GA104/GA106
- [x] TU102 compute parity baseline (`15/15` checks: `nvidia-smi`, CUDA parity, UVM, dmabuf export, NVDEC/NVENC, ffmpeg H.264/HEVC) recorded in [`#1616`](https://github.com/nvdriver/nvdriver/issues/1616)
- [x] TU102 `C57D`/`C57E` single-head DP-3 & DP-5 bringup, GOP quiesce, DPCD `0x00600` power control, and clean 3.3 ms teardown — local fix [`2aed5719`](https://github.com/nodewright/nvdriver/commit/2aed5719b3656604b5f9a3eb000534fa7268f002) posted on [`#2048`](https://github.com/nvdriver/nvdriver/issues/2048) (`17/17` DRM checks PASS on both outputs, zero `dmesg` warnings, `15/15` compute PASS on same boot)
- [ ] [`#1811`](https://github.com/nvdriver/nvdriver/pull/1811) merged upstream
- [ ] [`#1421`](https://github.com/nvdriver/nvdriver/pull/1421) merged upstream, then rebase `fix/tu102-display-2048` onto `master` and open clean PR closing [`#2048`](https://github.com/nvdriver/nvdriver/issues/2048)

### Phase 1 — Simultaneous Dual-Head KDE Wayland & `fbdev=1`
> **Status:** Offline engineering, verification, and staging complete (`feat/tu102-phase1-wayland`), awaiting bare-metal run.
- [ ] Drive both `3440×1440@75Hz` and `2560×1440@75Hz` simultaneously (`Head 0` + `Head 1`) with hardware cursors on both screens _(offline-engineered, verified, and staged; awaiting bare-metal run)_
- [ ] Verify `fbdev=1` boot console handoff (Plymouth, TTY switching, SDDM login) _(offline-engineered, verified, and staged; awaiting bare-metal run)_
- [ ] Boot Weston DRM Wayland first, then full KDE Plasma KWin Wayland session (explicit sync, XWayland, browser GPU compositing, DP audio) _(offline-engineered, verified, and staged; awaiting bare-metal run)_
- [ ] Stress-test Vulkan, DXVK, and VKD3D-Proton workloads under the 256 MiB non-ReBAR BAR1 aperture and fix any dual-head SOR, cursor, page-flip, or dynamic-BAR1 churn issues _(offline-engineered, verified, and staged; awaiting bare-metal run)_

### Phase 2 — Native `620.85.02` Userspace & GSP-RM on Turing (`gsp_tu10x.bin`)
> **Status:** In progress / staged offline — offline gates and module build/IBT checks complete on local `feat/tu102-phase2-gsp620` (`ga10x_gsp_rm=620.85.02`, `gsp_tu10x.bin` / `ucodes_tu10x.bin`), awaiting bare-metal field run against host `620.85.02` userspace.
- [ ] Test unmodified host `620.85.02` Wayland/Vulkan/OpenGL/CUDA stack over the current 580-mode R620 compat layer and catalog any gaps _(awaiting bare-metal run)_
- [ ] Bring up native `ga10x_gsp_rm=620.85.02` (GMCAPI) on TU10x using `gsp_tu10x.bin` and `ucodes_tu10x.bin` (lifting the current AD10x-only profile gate; also helps [`#1849`](https://github.com/nvdriver/nvdriver/issues/1849)) _(offline-engineered, verified, and staged on `feat/tu102-phase2-gsp620`; awaiting bare-metal field run)_
- [ ] Verify full `620.85.02` userspace parity without needing an isolated `580.196.07` userspace _(awaiting bare-metal field run)_

### Phase 3 — Daily-Driver Reliability
- [ ] DisplayPort hotplug & monitor power-cycle detection via GSP-RM hotplug event subscription ([`#2088`](https://github.com/nvdriver/nvdriver/issues/2088); active PRs [`#2097`](https://github.com/nvdriver/nvdriver/pull/2097), [`#2090`](https://github.com/nvdriver/nvdriver/pull/2090))
- [ ] Bare-metal S3 suspend/resume with GSP-RM, active dual-DP Wayland, and full VRAM/display restoration
- [ ] UVM `SIGKILL` / crashed-process isolation ([`#2089`](https://github.com/nvdriver/nvdriver/issues/2089)) and RC recovery so one bad client never takes down KWin
- [ ] Multi-day mixed desktop + gaming + CUDA soak with zero Xids, RPC timeouts, or memory leaks

### Phase 4 — Desktop Polish
- [ ] VRR / Adaptive Sync (`VRR_ENABLED` DRM property) for the `2560×1440@75Hz` monitor
- [ ] DRM color management (`GAMMA_LUT` / `CTM`) for KDE Night Light and ICC profiles
- [ ] DDC/CI over DP AUX/I2C for the `3440×1440@75Hz` monitor's KDE brightness slider
- [ ] Idle power (`P8`), clocks, acoustics, and fan-curve parity via `hwmon` / LACT compared against stock baseline

### Phase 5 — Peak & Better-Than-Stock Turing
- [ ] Paired benchmark suite against stock `620.85.02` (same kernel, identical thermals) covering compute, graphics, video, latency, and power
- [ ] Validate and tune Turing unlocks:
  - `disable_cuda_p2=1` (keep factory P0 memory clock during CUDA compute)
  - `unlock_nvenc_sessions=1` (remove consumer NVENC concurrent-session cap)
  - `gpc_clk_offset_mhz` / `mem_clk_offset_mhz` and V/F curve undervolt/boost tuning
  - Resident GSP-RM fast cold-start latency vs stock `nvidia.ko`
  - Uncapped PCIe / BAR1 P2P caps
- [ ] Profile and tune the 256 MiB non-ReBAR BAR1 dynamic-window hotpath under texture/geometry streaming pressure
- [ ] Track and evaluate upstream performance PRs/issues for TU102:
  - Framebuffer compression opt-in (`fb_compr`, [`#1865`](https://github.com/nvdriver/nvdriver/issues/1865))
  - Pre-zeroed VRAM allocation pool ([`#1864`](https://github.com/nvdriver/nvdriver/issues/1864))
  - Read-API-lock release during GSP-RM RPCs ([`#1866`](https://github.com/nvdriver/nvdriver/issues/1866))
  - Linux HMM / SVM pageable memory access (`CU_DEVICE_ATTRIBUTE_PAGEABLE_MEMORY_ACCESS`)

### Phase 6 — Permanent Daily-Driver Switchover
- [ ] Reproducible DKMS / akmod packaging that runs `tools/check_kernel_module.py` (`NV_RS_KERNEL_IBT=1`) on every kernel update (plus MOK signing if Secure Boot is enabled)
- [ ] Permanent dual GRUB menu configuration (`nvdriver` default + stock `nvidia` fallback entry)
- [ ] 7+ day continuous daily-driver soak on the primary desktop

---

## Upstream Tracking Table

| Item | Current State | Role on Roadmap |
|---|---|---|
| [`#1811`](https://github.com/nvdriver/nvdriver/pull/1811) | `OPEN`, `MERGEABLE`, CodeRabbit `APPROVED` | Phase 0 — Turing BAR1 flush & rebind |
| [`#1421`](https://github.com/nvdriver/nvdriver/pull/1421) | `OPEN`, `MERGEABLE` (merged recent `master`: `51bd3d7e` -> `33428215`) | Phase 0 — Upstream base for `#2048` (`C57D` usage bounds, `BlankHeadEvo`, DSC) |
| [`#2048`](https://github.com/nvdriver/nvdriver/issues/2048) | `OPEN` (local fix [`2aed5719`](https://github.com/nodewright/nvdriver/commit/2aed5719b3656604b5f9a3eb000534fa7268f002)) | Phase 0 — TU102 dual-DP bringup, DPMS & clean teardown |
| [`#771`](https://github.com/nvdriver/nvdriver/issues/771) | `OPEN` | Phase 0 — Original TU102 `0xbad0accf` BAR1 issue |
| [`#1616`](https://github.com/nvdriver/nvdriver/issues/1616) | `OPEN` | Phase 0 — Community validation matrix (TU102 row updated) |
| [`#2088`](https://github.com/nvdriver/nvdriver/issues/2088) | `OPEN` (active PRs [`#2097`](https://github.com/nvdriver/nvdriver/pull/2097), [`#2090`](https://github.com/nvdriver/nvdriver/pull/2090) by `@nishchaysinha`) | Phase 3 — GSP-RM DisplayPort hotplug events |
| [`#2097`](https://github.com/nvdriver/nvdriver/pull/2097) | `OPEN` (`@nishchaysinha`, refs `#2088`) | Phase 3 — `modeset: ask GSP-RM for display hotplug events` |
| [`#2090`](https://github.com/nvdriver/nvdriver/pull/2090) | `OPEN` (`@nishchaysinha`, refs `#2088`) | Phase 3 — `ga10x/events: retrigger a GSP interrupt that was pending before the arm` |
| [`#2089`](https://github.com/nvdriver/nvdriver/issues/2089) | `OPEN` | Phase 3 — UVM process-kill channel-stop ordering |
| [`#1849`](https://github.com/nvdriver/nvdriver/issues/1849) | `OPEN` | Phase 2 — GSP-RM boot when only `620.85.02` firmware is installed |

---

## TU102 Benchmark Scoreboard (Stock `620.85.02` vs `nvdriver`)

| Metric | Stock `620.85.02` | `nvdriver` | Delta | Notes |
|---|---:|---:|---:|---|
| Idle power / temp / fan (dual-DP desktop) | `61.2 W / 40 °C / 30%` | _TBD_ | _TBD_ | Host snapshot in P0 (re-measure both at settled idle) |
| Cold CUDA init (no `nvidia-persistenced`) | _TBD_ | _TBD_ | _TBD_ | Resident GSP-RM expected faster |
| VRAM STREAM Triad | _TBD_ | _TBD_ | _TBD_ | Test default vs `disable_cuda_p2=1` + offsets |
| VRAM D2D Copy | _TBD_ | _TBD_ | _TBD_ | Test default vs tuned |
| NVENC 1080p H.264 / HEVC | _TBD_ | _TBD_ | _TBD_ | Include concurrent stream cap (`unlock_nvenc_sessions=1`) |
| NVDEC 1080p H.264 / HEVC | _TBD_ | _TBD_ | _TBD_ | Include bitstream digest check |
| Vulkan / DXVK / VKD3D-Proton avg FPS & 1% low | _TBD_ | _TBD_ | _TBD_ | Dual-DP Wayland, 256 MiB BAR1 |
| Display teardown time (`rmmod`) | — | `3.3 ms` | — | 9 channel detaches/frees + client free, 100% drained (`2aed5719`) |
