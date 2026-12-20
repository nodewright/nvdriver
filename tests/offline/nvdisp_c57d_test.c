/* SPDX-License-Identifier: MIT */
/*
 * Offline C acceptance & regression tests for nvdriver/nvdriver#2048
 * (Turing TU102 C57D/C57E display init, GOP quiesce, DP link training,
 * Core-idle ordering, CRC32 inactive head, DRM vblank event/flip_done
 * cancellation on failed commit, and teardown order).
 *
 * Compiles and executes actual production C functions extracted from
 * kernel-open/nvidia-modeset/nvidia_rs_modeset.c and
 * kernel-open/nvidia-drm/nvidia_rs_drm.c against a deterministic mock
 * BAR0/FE/RM/DRM environment.
 */
#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define __KERNEL__ 1

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int32_t s32;
typedef int64_t s64;
typedef long long ktime_t;

#define PAGE_SIZE 4096U
#define U64_MAX UINT64_MAX
#define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))
#define BIT(n) (1U << (n))
#define __iomem
#define __aligned(x) __attribute__((aligned(x)))
#define container_of(ptr, type, member) \
	((type *)((char *)(ptr) - offsetof(type, member)))
#define min_t(type, x, y) ({ type _a = (x); type _b = (y); _a < _b ? _a : _b; })
#define READ_ONCE(x) (*(const volatile __typeof__(x) *)&(x))
#define WRITE_ONCE(x, v) (*(volatile __typeof__(x) *)&(x) = (v))
#define wmb() __asm__ __volatile__("" ::: "memory")
#define rmb() __asm__ __volatile__("" ::: "memory")

static inline void mock_sink_printf(const char *fmt, ...) { (void)fmt; }
#define pr_info(...) mock_sink_printf(__VA_ARGS__)
#define pr_warn(...) mock_sink_printf(__VA_ARGS__)
#define pr_warn_once(...) mock_sink_printf(__VA_ARGS__)
#define pr_info_ratelimited(...) mock_sink_printf(__VA_ARGS__)
#define pr_warn_ratelimited(...) mock_sink_printf(__VA_ARGS__)

#define GFP_KERNEL 0
#define kzalloc(sz, flags) calloc(1, (sz))
#define kcalloc(n, sz, flags) calloc((n), (sz))
#define kmalloc_array(n, sz, flags) calloc((n), (sz))
#define kfree(p) free(p)

static inline u64 div_u64(u64 dividend, u32 divisor)
{
	return dividend / divisor;
}

static inline ktime_t ktime_get(void) { return 0; }
static inline ktime_t ktime_sub(ktime_t a, ktime_t b) { return a - b; }
static inline long long ktime_to_ms(ktime_t a) { return a; }

static u32 mock_udelay_calls;
static u32 mock_usleep_calls;
static u32 mock_msleep_calls;
#define udelay(us) do { (void)(us); mock_udelay_calls++; } while (0)
#define usleep_range(a, b) do { (void)(a); (void)(b); mock_usleep_calls++; } while (0)
#define msleep(ms) do { (void)(ms); mock_msleep_calls++; } while (0)

struct list_head { struct list_head *next, *prev; };
#define LIST_HEAD_INIT(name) { &(name), &(name) }
#define LIST_HEAD(name) struct list_head name = LIST_HEAD_INIT(name)
static inline void INIT_LIST_HEAD(struct list_head *l) { l->next = l; l->prev = l; }
static inline bool list_empty(const struct list_head *l) { return l->next == l; }
static inline void list_add_tail(struct list_head *n, struct list_head *head)
{
	struct list_head *prev = head->prev;
	prev->next = n;
	n->prev = prev;
	n->next = head;
	head->prev = n;
}
static inline void list_del(struct list_head *e)
{
	e->prev->next = e->next;
	e->next->prev = e->prev;
}
static inline void list_del_init(struct list_head *e)
{
	list_del(e);
	INIT_LIST_HEAD(e);
}
static inline void list_move_tail(struct list_head *e, struct list_head *head)
{
	list_del(e);
	list_add_tail(e, head);
}
static inline void list_splice_init(struct list_head *list, struct list_head *head)
{
	if (!list_empty(list)) {
		struct list_head *first = list->next;
		struct list_head *last = list->prev;
		struct list_head *at = head->next;
		first->prev = head;
		head->next = first;
		last->next = at;
		at->prev = last;
		INIT_LIST_HEAD(list);
	}
}
#define list_first_entry(ptr, type, member) container_of((ptr)->next, type, member)
#define list_for_each_entry(pos, head, member) \
	for (pos = container_of((head)->next, __typeof__(*pos), member); \
	     &pos->member != (head); \
	     pos = container_of(pos->member.next, __typeof__(*pos), member))
#define list_for_each_entry_safe(pos, n, head, member) \
	for (pos = container_of((head)->next, __typeof__(*pos), member), \
	     n = container_of(pos->member.next, __typeof__(*pos), member); \
	     &pos->member != (head); \
	     pos = n, n = container_of(n->member.next, __typeof__(*n), member))

typedef struct { int counter; } atomic_t;
typedef struct { long long counter; } atomic64_t;
typedef struct { long counter; } atomic_long_t;
typedef struct { int refs; } refcount_t;
typedef struct { int dummy; } spinlock_t;
struct mutex { int dummy; };
struct work_struct { int dummy; };
struct delayed_work { struct work_struct work; };
struct ida { int dummy; };
struct file { int dummy; };
struct device { int dummy; };
struct pci_dev { struct device dev; };
struct dma_buf_attachment { int dummy; };
struct scatterlist { u64 dma_addr; };
struct sg_table { unsigned int nents; struct scatterlist *sgl; };
struct page { int dummy; };

#define ATOMIC_INIT(v) { (v) }
#define ATOMIC_LONG_INIT(v) { (v) }
#define ATOMIC64_INIT(v) { (v) }
#define atomic_read(v) ((v)->counter)
#define atomic_set(v, i) ((v)->counter = (i))
#define atomic_dec(v) ((v)->counter--)
#define atomic64_read(v) ((v)->counter)
#define atomic64_set(v, i) ((v)->counter = (i))
#define atomic64_inc_return(v) (++(v)->counter)
#define DEFINE_MUTEX(name) struct mutex name = {0}
#define DEFINE_SPINLOCK(name) spinlock_t name = {0}
#define DECLARE_WAIT_QUEUE_HEAD(name) int name = 0
#define mutex_lock(m) ((void)(m))
#define mutex_unlock(m) ((void)(m))
#define mutex_destroy(m) ((void)(m))
#define spin_lock_irqsave(l, f) do { (void)(l); (f) = 0UL; } while (0)
#define spin_unlock_irqrestore(l, f) do { (void)(l); (void)(f); } while (0)
#define cancel_delayed_work_sync(w) ((void)(w))
#define wake_up_all(wq) ((void)(wq))
#define ida_destroy(i) ((void)(i))
#define fput(f) ((void)(f))

/* ---- ABI types matching kernel-open/nvidia-modeset/nv_rs_kms_abi.h ---- */
#define NV_RS_KMS_MAX_GPUS        32
#define NV_RS_KMS_MAX_HEADS        4
#define NV_RS_KMS_MAX_CONNECTORS  16
#define NV_RS_KMS_EDID_MAX_BYTES 2048
#define NV_RS_KMS_ELD_MAX_BYTES    96U
#define NV_RS_KMS_ABI_FLAG_GMC  (1U << 0)
#define NV_RS_RM_OP_FREE         0x00U

enum nv_rs_kms_connector_type {
	NV_RS_KMS_CONN_UNKNOWN = 0,
	NV_RS_KMS_CONN_DP      = 1,
	NV_RS_KMS_CONN_HDMI    = 2,
	NV_RS_KMS_CONN_EDP     = 3,
	NV_RS_KMS_CONN_DVI     = 4,
	NV_RS_KMS_CONN_VGA     = 5,
	NV_RS_KMS_CONN_VIRTUAL = 6,
};

struct nv_rs_kms_gpu_caps {
	u32 gpu_id;
	u32 boot0;
	u32 arch_family;
	u8  display_present;
	u8  is_gsp_rm;
	u8  max_heads;
	u8  max_sors;
	u8  max_windows;
	u8  generic_page_kind;
	u8  page_kind_generation;
	u8  sector_layout;
	u32 disp_class;
	u32 sf_user_class;
	u32 core_channel_class;
	u32 window_channel_class;
	u32 window_imm_channel_class;
	u32 cursor_channel_class;
	u32 rm_abi_flags;
	u64 bar0_phys;
	u64 bar0_size;
	u64 bar1_phys;
	u64 bar1_size;
	void *os_device_ptr;
};

struct nv_rs_modeset_gpu_info {
	u32 gpu_id;
	struct {
		u32 domain;
		u8  bus;
		u8  slot;
		u8  function;
	} pci_info;
	u8  needs_numa_setup;
	void *os_device_ptr;
};

struct nv_rs_kms_connector_info {
	u32 dpy_id;
	u32 physical_index;
	u32 sor_index;
	u32 possible_heads;
	u32 type;
	u8  connected;
	u8  is_dp_mst;
	u8  internal;
	u8  display_type;
};

struct nv_rs_kms_mode_timings {
	u32 pixel_clock_khz;
	u32 hdisplay;
	u32 hsync_start;
	u32 hsync_end;
	u32 htotal;
	u32 vdisplay;
	u32 vsync_start;
	u32 vsync_end;
	u32 vtotal;
	u32 flags;
};

struct nv_rs_modeset_dma_buf {
	void *cpu_va;
	u64   dma_addr;
	u64   size;
	void *os_handle;
	bool  retained;
};

struct nv_rs_rm_free_cmd {
	u32 op;
	u32 pad;
	u32 h_root;
	u32 h_parent;
	u32 h_old;
	u32 status;
};

struct nv_rs_kms_memory {
	u64 handle_id;
	u64 size;
	u32 page_count;
	u8  block_linear;
	u8  compressible;
	u8  is_vidmem;
	u8  no_scanout;
	u64 vram_offset;
	u64 vram_token;
	u64 bar1_phys;
	u64 bar1_cookie;
	struct mutex bar1_lock;
	bool bar1_revoked;
	bool bar1_zap_done;
	struct mutex bar1_revoke_lock;
	struct list_head bar1_revokers;
	u32 rm_mem_handle;
	u32 rm_ctxdma_handle;
	u64 sysmem_pin_token;
	struct page **pages;
	void *kmap_addr;
	u32 refcount;
};

struct nv_rs_kms_prime_pin {
	struct list_head link;
	refcount_t refs;
	struct dma_buf_attachment *attach;
	struct sg_table *sgt;
	struct device *dev;
	u32 gpu_id;
	u32 h_client;
	u32 retained_head_mask;
	bool retained;
};

struct nv_rs_modeset_parked_scanout_mem {
	struct list_head link;
	u32 gpu_id;
	u32 h_client;
	u8  is_vidmem;
	u32 page_count;
	u64 vram_token;
	u64 bar1_cookie;
	u64 sysmem_pin_token;
	struct page **pages;
	void *kmap_addr;
	struct sg_table *sysmem_dma_sgt;
	struct device *sysmem_dma_dev;
};

struct nv_rs_kms_head_commit {
	u32 head;
	u32 dpy_id;
	u32 connector_type;
	u32 sor_index;
	u8  enable;
	u8  tearing;
	u8  primary_submitted;
	u8  cursor_submitted;
	u8  virtual_scanout;
	u64 hw_vblank_seq;
	u64 primary_submit_seq;
	u64 cursor_submit_seq;
	struct nv_rs_kms_mode_timings mode;
	struct nv_rs_kms_memory *primary_mem;
	u64 primary_dma_addr;
	u32 fb_width;
	u32 fb_height;
	u32 fb_pitch;
	u32 fb_format;
	u64 fb_modifier;
	u32 fb_offset;
	u32 src_x;
	u32 src_y;
	u32 src_w;
	u32 src_h;
	struct nv_rs_kms_memory *cursor_mem;
	s32 cursor_x;
	s32 cursor_y;
	u32 cursor_w;
	u32 cursor_h;
	u8  audio_eld[NV_RS_KMS_ELD_MAX_BYTES];
	u8  audio_eld_len;
	u8  audio_max_freq;
	u8  audio_pad[2];
};

struct nv_rs_kms_drm_callbacks {
	void (*gpu_probe)(u32 gpu_id);
	void (*gpu_remove)(u32 gpu_id);
	void (*gpu_suspend)(u32 gpu_id);
	void (*gpu_resume)(u32 gpu_id);
	void (*hotplug)(u32 gpu_id, u32 dpy_mask);
	void (*vblank)(u32 gpu_id, u32 head, bool hw_vblank, u64 hw_vblank_seq);
};

/* ---- Extracted production constants and structs from nvidia_rs_modeset.c ---- */
#include "modeset_defs.inc"
#include "modeset_structs.inc"

/* ---- Mock BAR0 / FE / DMA / RM / Event Trace Infrastructure ---- */
#define MOCK_BAR0_BYTES  0x60000U
#define MOCK_FE_BYTES    0x20000U

static u32 mock_bar0[MOCK_BAR0_BYTES / 4U];
static u32 mock_fe[MOCK_FE_BYTES / 4U];
static u8  mock_core_pb_ring[NVDISP_PB_RING_BYTES];
static u8  mock_win_pb_ring[NV_RS_KMS_MAX_HEADS][NVDISP_PB_RING_BYTES];
static u8  mock_notify_ring[NVDISP_NOTIFIER_SIZE];
static u32 mock_crc_notifier_words[NV_RS_KMS_MAX_HEADS][1024];

enum mock_event_kind {
	EV_RM_ALLOC = 1,
	EV_RM_CONTROL,
	EV_RM_FREE,
	EV_DETACH_PUSHBUF,
	EV_DMA_FREE,
	EV_DMA_PARK,
	EV_IOUNMAP_FE,
	EV_IOUNMAP_BAR0,
	EV_FE_WRITE,
	EV_CORE_KICKOFF,
	EV_WIN_KICKOFF,
};

struct mock_event {
	enum mock_event_kind kind;
	u32 a0, a1, a2, a3;
	u32 payload_words[8];
};

static struct mock_event ev_log[512];
static u32 ev_log_n;

static void log_ev_push(enum mock_event_kind kind, u32 a0, u32 a1, u32 a2, u32 a3,
			const void *payload, u32 payload_size)
{
	assert(ev_log_n < ARRAY_SIZE(ev_log));
	struct mock_event *e = &ev_log[ev_log_n++];
	memset(e, 0, sizeof(*e));
	e->kind = kind;
	e->a0 = a0;
	e->a1 = a1;
	e->a2 = a2;
	e->a3 = a3;
	if (payload && payload_size > 0U) {
		u32 n = payload_size < sizeof(e->payload_words) ?
			payload_size : (u32)sizeof(e->payload_words);
		memcpy(e->payload_words, payload, n);
	}
}

struct mock_pb_write {
	u32 ch; /* 0xff = core, 0..3 = win */
	u32 method;
	u32 data;
};

static struct mock_pb_write pb_writes[256];
static u32 pb_writes_n;

static bool mock_core_advance_get_on_kickoff = true;
static u32  mock_core_stall_at_get = 0U;
static bool mock_win_advance_get_on_kickoff = true;
static u32  mock_win_stall_at_get[NV_RS_KMS_MAX_HEADS];
static bool mock_win_blank_clears_armed = true;
static u32  mock_fe_pbclient_writes = 0U;
static u32  mock_boot_display_mask = 0U;
static u32  mock_dpcd_600_val = 0x01U; /* D0 by default; 0x02 for D3 sleep test */
static u32  mock_or_type = 0U;
static u32  mock_or_proto = 0U;
static u32  mock_or_index = 0U;
static u32  mock_or_get_info_st = 0U;
static u32  mock_conn_state_st = 0U;
static u32  mock_conn_state_mask = 0xffffffffU;
static u8   mock_dpcd_00_rev = 0x14U;
static bool mock_dp_aux_600_fail = false;
static bool mock_dp_aux_00_fail = false;
static u8   mock_dpcd_01[2] = { 0x14U, 0x84U }; /* HBR2, 4 lanes + EF */
static u8   mock_dpcd_0e = 0x00U;
static u32  mock_dp_ctrl_fail_once = 0U;
static u32  mock_dp_ctrl_st = 0U;
static bool mock_dsc_plan_enable = false;
static u32  mock_dpcd_160_writes = 0U;
static u8   mock_dpcd_160_last = 0U;
static u32  mock_sor_assign_mask = 0U;
static u32  mock_sor_assign_idx = 0U;
static u32  mock_decode_crc_calls = 0U;
static u32  mock_next_dma_handle = 100U;
static u32  mock_core_pb_last_scanned_put = 0U;
static u32  mock_win_pb_last_scanned_put[NV_RS_KMS_MAX_HEADS];
static bool mock_core_is_c9 = false;

static void mock_scan_pb_range(u32 ch, const u8 *ring, u32 *last_put, u32 new_put)
{
	u32 pos = *last_put;
	while (pos < new_put && pos + 8U <= NVDISP_PB_RING_BYTES) {
		u32 hdr = 0U, data = 0U;
		memcpy(&hdr, ring + pos, 4U);
		if (hdr == 0x20000000U) { /* JUMP_0 */
			pos = 0U;
			break;
		}
		memcpy(&data, ring + pos + 4U, 4U);
		if (pb_writes_n < ARRAY_SIZE(pb_writes)) {
			pb_writes[pb_writes_n].ch = ch;
			pb_writes[pb_writes_n].method = hdr & 0xfffcU;
			pb_writes[pb_writes_n].data = data;
			pb_writes_n++;
		}
		pos += 8U;
	}
	*last_put = new_put;
}

static u32 mock_readl(const volatile void *addr)
{
	uintptr_t p = (uintptr_t)addr;
	uintptr_t b0 = (uintptr_t)mock_bar0;
	uintptr_t fe = (uintptr_t)mock_fe;

	if (p >= b0 && p + 4U <= b0 + sizeof(mock_bar0)) {
		u32 off = (u32)(p - b0);
		return mock_bar0[off >> 2];
	}
	if (p >= fe && p + 4U <= fe + sizeof(mock_fe)) {
		u32 off = (u32)(p - fe);
		return mock_fe[off >> 2];
	}
	assert(0 && "unexpected readl address");
	return 0U;
}

static void mock_writel(u32 val, volatile void *addr)
{
	uintptr_t p = (uintptr_t)addr;
	uintptr_t b0 = (uintptr_t)mock_bar0;
	uintptr_t fe = (uintptr_t)mock_fe;

	if (p >= b0 && p + 4U <= b0 + sizeof(mock_bar0)) {
		u32 off = (u32)(p - b0);
		mock_bar0[off >> 2] = val;
		if (off == 0x0000U) { /* Core PUT doorbell */
			mock_scan_pb_range(0xffU, mock_core_pb_ring,
					   &mock_core_pb_last_scanned_put, val);
			log_ev_push(EV_CORE_KICKOFF, val, 0U, 0U, 0U, NULL, 0U);
			if (mock_core_advance_get_on_kickoff)
				mock_bar0[0x0004U >> 2] = val;
			else if (mock_core_stall_at_get != 0U)
				mock_bar0[0x0004U >> 2] = mock_core_stall_at_get;
		} else if (off >= 0x10000U && off < 0x14000U && (off & 0xfffU) == 0U) {
			u32 h = (off - 0x10000U) / 0x1000U;
			u32 prev_pb_n = pb_writes_n;
			mock_scan_pb_range(h, mock_win_pb_ring[h],
					   &mock_win_pb_last_scanned_put[h], val);
			log_ev_push(EV_WIN_KICKOFF, h, val, 0U, 0U, NULL, 0U);
			if (mock_win_blank_clears_armed) {
				bool saw_zero_iso = false;
				for (u32 idx = prev_pb_n; idx < pb_writes_n; idx++) {
					if (pb_writes[idx].ch == h &&
					    ((!mock_core_is_c9 &&
					      pb_writes[idx].method == 0x0240U &&
					      pb_writes[idx].data == 0U) ||
					     (mock_core_is_c9 &&
					      pb_writes[idx].method == 0x0670U &&
					      pb_writes[idx].data == 0U))) {
						saw_zero_iso = true;
					}
				}
				if (saw_zero_iso) {
					u32 armed_base = 0x10800U + h * 0x1000U;
					mock_bar0[(armed_base + 0x0240U) >> 2] = 0U;
					mock_bar0[(armed_base + 0x0260U) >> 2] = 0U;
					mock_bar0[(armed_base + 0x0658U) >> 2] = 0U;
					mock_bar0[(armed_base + 0x0670U) >> 2] = 0U;
				}
			}
			if (mock_win_advance_get_on_kickoff)
				mock_bar0[(0x10000U + h * 0x1000U + 0x004U) >> 2] = val;
			else if (mock_win_stall_at_get[h] != 0U)
				mock_bar0[(0x10000U + h * 0x1000U + 0x004U) >> 2] = mock_win_stall_at_get[h];
		}
		return;
	}
	if (p >= fe && p + 4U <= fe + sizeof(mock_fe)) {
		u32 off = (u32)(p - fe);
		mock_fe[off >> 2] = val;
		if (off == 0x10010U || off == 0x10014U)
			mock_fe_pbclient_writes++;
		log_ev_push(EV_FE_WRITE, off, val, 0U, 0U, NULL, 0U);
		return;
	}
	assert(0 && "unexpected writel address");
}

#define readl(p) mock_readl((const volatile void *)(p))
#define writel(v, p) mock_writel((u32)(v), (volatile void *)(p))

static void iounmap(void *p)
{
	if (p == mock_fe)
		log_ev_push(EV_IOUNMAP_FE, 0U, 0U, 0U, 0U, NULL, 0U);
	else if (p == mock_bar0)
		log_ev_push(EV_IOUNMAP_BAR0, 0U, 0U, 0U, 0U, NULL, 0U);
}

static bool ca_multi = false;
static bool ca_rgb8 = false;
static bool ca_sst = false;
static bool detach_pushbuf = true;

static void reset_mocks(void)
{
	memset(mock_bar0, 0, sizeof(mock_bar0));
	memset(mock_fe, 0, sizeof(mock_fe));
	memset(mock_core_pb_ring, 0, sizeof(mock_core_pb_ring));
	memset(mock_win_pb_ring, 0, sizeof(mock_win_pb_ring));
	memset(mock_notify_ring, 0, sizeof(mock_notify_ring));
	memset(mock_crc_notifier_words, 0, sizeof(mock_crc_notifier_words));
	memset(ev_log, 0, sizeof(ev_log));
	ev_log_n = 0;
	memset(pb_writes, 0, sizeof(pb_writes));
	pb_writes_n = 0;
	mock_udelay_calls = 0;
	mock_usleep_calls = 0;
	mock_msleep_calls = 0;
	mock_core_advance_get_on_kickoff = true;
	mock_core_stall_at_get = 0U;
	mock_win_advance_get_on_kickoff = true;
	memset(mock_win_stall_at_get, 0, sizeof(mock_win_stall_at_get));
	mock_win_blank_clears_armed = true;
	mock_fe_pbclient_writes = 0U;
	mock_boot_display_mask = 0U;
	mock_dpcd_600_val = 0x01U;
	mock_or_type = 0U;
	mock_or_proto = 0U;
	mock_or_index = 0U;
	mock_or_get_info_st = 0U;
	mock_conn_state_st = 0U;
	mock_conn_state_mask = 0xffffffffU;
	mock_dpcd_00_rev = 0x14U;
	mock_dp_aux_600_fail = false;
	mock_dp_aux_00_fail = false;
	mock_dpcd_01[0] = 0x14U;
	mock_dpcd_01[1] = 0x84U;
	mock_dpcd_0e = 0x00U;
	mock_dp_ctrl_fail_once = 0U;
	mock_dp_ctrl_st = 0U;
	mock_dsc_plan_enable = false;
	mock_dpcd_160_writes = 0U;
	mock_dpcd_160_last = 0U;
	mock_sor_assign_mask = 0U;
	mock_sor_assign_idx = 0U;
	mock_decode_crc_calls = 0U;
	mock_next_dma_handle = 100U;
	mock_core_pb_last_scanned_put = 0U;
	memset(mock_win_pb_last_scanned_put, 0, sizeof(mock_win_pb_last_scanned_put));
	mock_core_is_c9 = false;
	ca_multi = false;
	ca_rgb8 = false;
	ca_sst = false;
}

/* ---- External symbol stubs required by extracted nvidia_rs_modeset.c ---- */
static u32 nv_rs_modeset_enumerate_gpus(void *gpu_info)
{
	struct nv_rs_modeset_gpu_info *infos = (struct nv_rs_modeset_gpu_info *)gpu_info;
	memset(infos, 0, sizeof(*infos));
	infos[0].gpu_id = 1U;
	return 1U;
}

static void nv_rs_modeset_close_gpu(u32 gpu_id, void *sp)
{
	(void)gpu_id; (void)sp;
}

static bool nv_rs_modeset_unregister_irq_callback(u32 slot)
{
	(void)slot;
	return true;
}

static u64 nv_rs_modeset_hw_vblank_seq(u32 gpu_id, u32 head)
{
	(void)gpu_id; (void)head;
	return 1ULL;
}

static int nv_rs_modeset_dma_alloc(u32 gpu_id, u64 size, struct nv_rs_modeset_dma_buf *out)
{
	static u32 win_idx = 0U;
	(void)gpu_id;
	memset(out, 0, sizeof(*out));
	out->size = size;
	out->os_handle = (void *)(uintptr_t)(mock_next_dma_handle++);
	if (size == NVDISP_NOTIFIER_SIZE && out->os_handle == (void *)(uintptr_t)100U) {
		out->cpu_va = mock_notify_ring;
		out->dma_addr = 0x100000ULL;
	} else if (size == NVDISP_PB_RING_BYTES) {
		if (out->os_handle == (void *)(uintptr_t)101U) {
			out->cpu_va = mock_core_pb_ring;
			out->dma_addr = 0x200000ULL;
			win_idx = 0U;
		} else {
			u32 idx = win_idx++ % NV_RS_KMS_MAX_HEADS;
			out->cpu_va = mock_win_pb_ring[idx];
			out->dma_addr = 0x300000ULL + idx * 0x10000ULL;
		}
	} else {
		out->cpu_va = mock_crc_notifier_words[0];
		out->dma_addr = 0x400000ULL;
	}
	return 0;
}

static void nv_rs_modeset_dma_free(struct nv_rs_modeset_dma_buf *buf)
{
	log_ev_push(EV_DMA_FREE, (u32)(uintptr_t)buf->os_handle, (u32)buf->size, 0U, 0U, NULL, 0U);
	buf->os_handle = NULL;
	buf->cpu_va = NULL;
}

static void nv_rs_modeset_dma_park(struct nv_rs_modeset_dma_buf *buf, u32 gpu_id, u32 h_client)
{
	log_ev_push(EV_DMA_PARK, (u32)(uintptr_t)buf->os_handle, gpu_id, h_client, 0U, NULL, 0U);
	buf->os_handle = NULL;
}

static u32 nv_rs_modeset_gsp_register_mem(u32 gpu_id, u32 h_client, u32 h_device,
					  u32 h_memory, u32 h_class,
					  u64 phys_addr, u64 size,
					  u32 pte_kind, u32 flags)
{
	(void)gpu_id; (void)h_client; (void)h_device; (void)h_memory; (void)h_class;
	(void)phys_addr; (void)size; (void)pte_kind; (void)flags;
	return 0U;
}

static u32 nv_rs_modeset_gsp_alloc_ctxdma(u32 gpu_id, u32 h_client, u32 h_device,
					  u32 h_subdevice, u32 h_ctxdma,
					  u32 h_memory, u32 flags,
					  u64 offset, u64 limit)
{
	(void)gpu_id; (void)h_client; (void)h_device; (void)h_subdevice; (void)h_ctxdma;
	(void)h_memory; (void)flags; (void)offset; (void)limit;
	return 0U;
}

static u32 nv_rs_modeset_gsp_bind_ctxdma(u32 gpu_id, u32 h_client, u32 h_channel, u32 h_ctxdma)
{
	(void)gpu_id; (void)h_client; (void)h_channel; (void)h_ctxdma;
	return 0U;
}

static u32 nv_rs_modeset_gsp_detach_pushbuf(u32 gpu_id, u32 h_client, u32 h_class, u32 h_instance)
{
	log_ev_push(EV_DETACH_PUSHBUF, gpu_id, h_client, h_class, h_instance, NULL, 0U);
	return 0U;
}

static void nv_rs_irq_stats_dump(void) {}
static void nv_rs_modeset_prime_pin_put(struct nv_rs_kms_prime_pin *pin) { (void)pin; }

static int nv_rs_modeset_plan_dp_dsc(const u8 *dp_caps_raw, u32 dp_caps_len,
				     const u8 *sink_dpcd_60, u32 sink_dpcd_60_len,
				     const void *mode, void *out_plan)
{
	(void)dp_caps_raw; (void)dp_caps_len; (void)sink_dpcd_60; (void)sink_dpcd_60_len;
	(void)mode;
	if (mock_dsc_plan_enable && out_plan) {
		struct nv_rs_dp_dsc_plan *pl = (struct nv_rs_dp_dsc_plan *)out_plan;
		memset(pl, 0, sizeof(*pl));
		pl->dsc_enabled = 1U;
		pl->bpp_x16 = 128U;
		pl->slice_count = 4U;
		pl->slice_width = 960U;
		pl->slice_height = 108U;
		pl->link_bw = 0x14U;
		pl->lane_count = 4U;
		pl->tu_size = 64U;
		pl->watermark = 10U;
		return 0;
	}
	return -95;
}

static int nv_rs_modeset_calc_dp_sst_watermark(const u8 *dp_caps_raw, u32 dp_caps_len,
					       u32 link_bw, u32 lanes, u64 pclk_hz,
					       u32 hactive, u32 htotal, u32 bpc,
					       u32 *out_tu_size, u32 *out_watermark,
					       u32 *out_hblank_sym, u32 *out_vblank_sym)
{
	(void)dp_caps_raw; (void)dp_caps_len; (void)link_bw; (void)lanes;
	(void)pclk_hz; (void)bpc;
	if (hactive <= 60U || htotal <= hactive)
		return -22;
	*out_tu_size = 64U;
	*out_watermark = 20U;
	*out_hblank_sym = 32U;
	*out_vblank_sym = 128U;
	return 0;
}

static int nv_rs_nvkms_decode_crc32_notifier(const u32 *words, u32 *comp_out,
					     u32 *rg_out, u32 *out_out)
{
	mock_decode_crc_calls++;
	if (comp_out) *comp_out = words[0];
	if (rg_out)   *rg_out = words[1];
	if (out_out)  *out_out = words[2];
	return 0;
}

struct nv_rs_rm_op_hdr { u32 op; };

/* Forward declarations for structs used in nv_rs_modeset_op before modeset_funcs.inc */
struct nv_rm_op_alloc_cmd;
struct nv_rm_op_control_cmd;
struct nv0073_get_num_heads_params;

static void nv_rs_modeset_op(void *sp, void *ops_cmd)
{
	u32 op = *(const u32 *)ops_cmd;
	(void)sp;

	if (op == 0x15U) { /* NV_RM_OP_ALLOC */
		struct nv_rm_op_alloc_cmd *c = (struct nv_rm_op_alloc_cmd *)ops_cmd;
		if (c->h_class == 0x0000U)
			c->h_new = 0xc1d00001U;
		c->status = 0U;
		log_ev_push(EV_RM_ALLOC, c->h_parent, c->h_new, c->h_class, 0U, NULL, 0U);
	} else if (op == 0x36U) { /* NV_RM_OP_CONTROL */
		struct nv_rm_op_control_cmd *c = (struct nv_rm_op_control_cmd *)ops_cmd;
		u8 *p = (u8 *)(uintptr_t)c->params;
		u32 st = 0U;

		if (c->cmd == 0x00730102U) { /* GET_NUM_HEADS */
			struct nv0073_get_num_heads_params *hp =
				(struct nv0073_get_num_heads_params *)(uintptr_t)c->params;
			hp->num_heads = 4U;
		} else if (c->cmd == 0x0073011eU) { /* GET_BOOT_DISPLAYS */
			memcpy(p + 4, &mock_boot_display_mask, 4U);
		} else if (c->cmd == 0x00731152U) { /* DFP_ASSIGN_SOR */
			u32 dpy = 0U;
			memcpy(&dpy, p + 4, 4U);
			if ((dpy & mock_sor_assign_mask) == dpy && mock_sor_assign_idx < 4U) {
				u32 one = 1U;
				memcpy(p + 0x28 + mock_sor_assign_idx * 8U, &dpy, 4U);
				memcpy(p + 0x2c + mock_sor_assign_idx * 8U, &one, 4U);
			}
		} else if (c->cmd == 0x00731369U) { /* DP_GET_CAPS */
			u32 rate = 4U, vers = 0x3U, uhbr = 0U;
			memcpy(p + 0x08, &rate, 4U);
			memcpy(p + 0x0c, &vers, 4U);
			memcpy(p + 0x10, &uhbr, 4U);
		} else if (c->cmd == 0x0073028bU) { /* OR_GET_INFO */
			if (mock_or_get_info_st != 0U) {
				st = mock_or_get_info_st;
			} else if (mock_or_type != 0U) {
				memcpy(p + 0x08, &mock_or_index, 4U);
				memcpy(p + 0x0c, &mock_or_type, 4U);
				memcpy(p + 0x10, &mock_or_proto, 4U);
			}
		} else if (c->cmd == 0x00730108U) { /* GET_CONNECT_STATE */
			u32 req_mask = 0U;
			memcpy(&req_mask, p + 0x08, 4U);
			if (mock_conn_state_st != 0U) {
				st = mock_conn_state_st;
			} else {
				u32 out_mask = req_mask & mock_conn_state_mask;
				memcpy(p + 0x08, &out_mask, 4U);
			}
		} else if (c->cmd == 0x00731341U) { /* DP_AUXCH_CTRL */
			u32 aux_cmd = 0U, addr = 0U, sz_in = 0U;
			u32 nbytes, reply = 0U;
			memcpy(&aux_cmd, p + 0x0c, 4U);
			memcpy(&addr, p + 0x10, 4U);
			memcpy(&sz_in, p + 0x24, 4U);
			nbytes = sz_in + 1U;
			if (aux_cmd == 0x09U) { /* READ */
				if (addr == 0x00600U) {
					if (mock_dp_aux_600_fail)
						st = 0x1fU;
					else
						p[0x14] = (u8)mock_dpcd_600_val;
				} else if (addr == 0x00000U) {
					if (mock_dp_aux_00_fail)
						st = 0x1fU;
					else
						p[0x14] = mock_dpcd_00_rev;
				} else if (addr == 0x0000eU) {
					p[0x14] = mock_dpcd_0e;
				} else if (addr == 0x00001U) {
					memcpy(p + 0x14, mock_dpcd_01, 2U);
				} else if (mock_dsc_plan_enable && addr == 0x00060U) {
					p[0x14] = 0x01U; /* DSC supported */
				} else if (mock_dsc_plan_enable && addr == 0x00090U) {
					p[0x14] = 0x01U; /* FEC capable */
				} else {
					st = 0x1fU;
				}
			} else if (aux_cmd == 0x08U) { /* WRITE */
				if (addr == 0x00600U) {
					if (mock_dp_aux_600_fail)
						st = 0x1fU;
					else
						mock_dpcd_600_val = p[0x14];
				} else if (mock_dsc_plan_enable &&
					   (addr == 0x00120U || addr == 0x00160U)) {
					if (addr == 0x00160U) {
						mock_dpcd_160_writes++;
						mock_dpcd_160_last = p[0x14];
					}
				} else {
					st = 0x1fU;
				}
			}
			memcpy(p + 0x24, &nbytes, 4U);
			memcpy(p + 0x28, &reply, 4U);
		} else if (c->cmd == 0x00731343U) { /* DP_CTRL */
			if (mock_dp_ctrl_fail_once > 0U) {
				mock_dp_ctrl_fail_once--;
				st = 0x1fU;
			} else {
				st = mock_dp_ctrl_st;
			}
		}
		c->status = st;
		log_ev_push(EV_RM_CONTROL, c->h_object, c->cmd, c->params_size, st, p, c->params_size);
	} else if (op == NV_RS_RM_OP_FREE) {
		struct nv_rs_rm_free_cmd *c = (struct nv_rs_rm_free_cmd *)ops_cmd;
		c->status = 0U;
		log_ev_push(EV_RM_FREE, c->h_root, c->h_parent, c->h_old, 0U, NULL, 0U);
	}
}

/* Globals expected by extracted nvidia_rs_modeset.c functions */
static DEFINE_MUTEX(nv_rs_kms_lock);
static LIST_HEAD(nv_rs_kms_devices);
static DEFINE_SPINLOCK(nv_rs_kms_closing_lock);
static LIST_HEAD(nv_rs_kms_closing_devices);
static DECLARE_WAIT_QUEUE_HEAD(nv_rs_kms_close_wq);
static struct nv_rs_kms_retained_dsc_cleanup
	nv_rs_retained_dsc_cleanups[NV_RS_KMS_MAX_RETAINED_DSC];
static LIST_HEAD(nv_rs_retained_session_list);
static LIST_HEAD(nv_rs_kms_retiring_sessions);
static atomic64_t nv_rs_retire_seq_gen = ATOMIC64_INIT(0);

/* Stubs for non-target helpers referenced by kms_init/close/commit */
static struct pci_dev *kms_hda_sibling_get(struct nv_rs_kms_device *dev) { (void)dev; return NULL; }
static int pm_runtime_resume_and_get(struct device *d) { (void)d; return 0; }
static void pm_runtime_put_autosuspend(struct device *d) { (void)d; }
static void pci_dev_put(struct pci_dev *p) { (void)p; }
static void kms_free_memory_entry(struct nv_rs_kms_device *dev, struct nv_rs_kms_mem_entry *e)
{
	(void)dev; (void)e;
}
static void kms_free_memory_entry_gpu(u32 gpu_id, u32 h_client, struct nv_rs_kms_mem_entry *e)
{
	(void)gpu_id; (void)h_client; (void)e;
}
static void kms_release_retained_mem_list(struct list_head *list) { (void)list; }
static void kms_retire_retained_sessions(u32 gpu_id, bool filter_gpu)
{
	(void)gpu_id; (void)filter_gpu;
}

/* Forward declarations matching nvidia_rs_modeset.c */
static u32 kms_rm_control(u32 h_client, u32 h_object, u32 cmd, void *params, u32 size);
static void kms_dp_mark_dsc_cleanup(struct nv_rs_kms_device *dev, u32 sink_bits,
				    u32 fec_bits, u32 fec_ready_bits);
static u32 kms_dp_pending_dsc_mask_locked(const struct nv_rs_kms_device *dev);
static u32 kms_dp_pending_dsc_mask(const struct nv_rs_kms_device *dev);
static bool kms_dp_teardown_dsc_gsp(struct nv_rs_kms_device *dev, u32 dpy_id);
static int kms_set_monitor_power_gsp(struct nv_rs_kms_device *dev, u32 dpy_id, bool on);
static bool kms_head_needs_quiesce(const struct nv_rs_kms_head_state *hs);
static bool kms_hw_detach_head_core(struct nv_rs_kms_device *dev, u32 head);
static void kms_audio_disable_head(struct nv_rs_kms_device *dev,
				   struct nv_rs_kms_head_state *hs,
				   bool pre_modeset);
static bool nvdisp_pb_make_room(void __iomem *ch_ctrl,
				struct nv_rs_modeset_dma_buf *pb,
				u32 *put, u32 need_bytes);
static inline void nvdisp_pb_push1(struct nv_rs_modeset_dma_buf *pb, u32 *put,
				   u32 method_byte_off, u32 data);
static inline void nvdisp_pb_kickoff(void __iomem *ch_ctrl, u32 put_byte_off);
static bool nvdisp_pb_wait_idle(void __iomem *ch_ctrl, u32 target_put);
static void kms_quiesce_boot_firmware_scanout(struct nv_rs_kms_device *dev,
						u32 head_count);

#include "modeset_funcs.inc"

/* ---- Extracted production nv_rs_crtc_atomic_flush() from nvidia_rs_drm.c ---- */
#define DRM_FORMAT_MOD_INVALID UINT64_MAX
#define NV_RS_GEM_DMABUF 2
#define NV_RS_FB_RETIRE_VBLANKS 2U
#define DMA_TO_DEVICE 1

static void dma_sync_sgtable_for_device(struct device *dev, struct sg_table *sgt, int dir)
{
	(void)dev; (void)sgt; (void)dir;
}
#define sg_dma_address(sg) ((sg)->dma_addr)

struct drm_format_info { u32 format; };
struct drm_gem_object { int refs; };
struct drm_framebuffer {
	struct { u32 id; } base;
	int refs;
	u32 width, height;
	u32 pitches[4], offsets[4];
	u64 modifier;
	const struct drm_format_info *format;
	struct drm_gem_object *obj[4];
};
struct nv_rs_gem_object {
	struct drm_gem_object base;
	int kind;
	struct nv_rs_kms_memory *kms_mem;
	struct sg_table *import_sgt;
	struct sg_table *fbdev_sgt;
	struct nv_rs_kms_prime_pin *prime_pin;
};
struct drm_display_mode {
	int clock;
	u32 hdisplay, hsync_start, hsync_end, htotal;
	u32 vdisplay, vsync_start, vsync_end, vtotal;
	u32 flags;
};

struct completion {
	u32 completed_calls;
	bool released;
};
struct drm_crtc_commit {
	struct completion flip_done;
};
struct drm_pending_event {
	struct completion *completion;
	void (*completion_release)(struct completion *);
};
struct drm_pending_vblank_event {
	struct drm_pending_event base;
};
struct drm_crtc_state {
	bool active;
	bool async_flip;
	struct drm_display_mode adjusted_mode;
	struct drm_pending_vblank_event *event;
	struct drm_crtc_commit *commit;
};
struct drm_plane_state {
	struct drm_framebuffer *fb;
	bool visible;
	s32 crtc_x, crtc_y;
	u32 crtc_w, crtc_h;
	u32 src_x, src_y, src_w, src_h;
};
struct drm_plane { struct drm_plane_state *state; };
struct drm_device;
struct drm_crtc {
	struct drm_device *dev;
	struct drm_plane *primary;
	struct drm_plane *cursor;
	struct drm_crtc_state *state;
};
struct drm_connector_state { struct drm_crtc *crtc; };
struct drm_connector { struct drm_connector_state *state; };
struct nv_rs_drm_connector {
	struct drm_connector base;
	struct nv_rs_kms_connector_info info;
};
typedef struct {
	struct drm_crtc_state *new_crtc_state;
	struct drm_plane *primary_plane;
	struct drm_plane *cursor_plane;
} nv_rs_drm_atomic_state_t;

struct nv_rs_drm_device;
struct drm_device {
	struct nv_rs_drm_device *nv;
	spinlock_t event_lock;
};

/* Spy counters for nv_rs_crtc_atomic_flush() */
static u32 spy_vblank_get_calls;
static u32 spy_arm_vblank_calls;
static u32 spy_send_vblank_calls;
static int mock_drm_commit_rc;
static int mock_drm_vblank_get_rc;

static int drm_crtc_vblank_get(struct drm_crtc *c)
{
	(void)c;
	spy_vblank_get_calls++;
	return mock_drm_vblank_get_rc;
}
static void drm_crtc_arm_vblank_event(struct drm_crtc *c, struct drm_pending_vblank_event *e)
{
	(void)c; (void)e;
	spy_arm_vblank_calls++;
}
static void drm_crtc_send_vblank_event(struct drm_crtc *c, struct drm_pending_vblank_event *e)
{
	(void)c; (void)e;
	spy_send_vblank_calls++;
}
static void drm_framebuffer_put(struct drm_framebuffer *fb) { fb->refs--; }
static struct drm_crtc_state *drm_atomic_get_new_crtc_state(nv_rs_drm_atomic_state_t *s,
							    struct drm_crtc *c)
{
	(void)c;
	return s ? s->new_crtc_state : NULL;
}

static inline struct nv_rs_drm_device *to_nv_drm_dev(struct drm_device *d) { return d->nv; }
static inline struct nv_rs_drm_crtc *to_nv_crtc(struct drm_crtc *c) { return (struct nv_rs_drm_crtc *)c; }
static inline struct nv_rs_drm_fb *to_nv_fb(struct drm_framebuffer *f) { return (struct nv_rs_drm_fb *)f; }
static inline struct nv_rs_gem_object *to_nv_gem(struct drm_gem_object *o)
{
	return container_of(o, struct nv_rs_gem_object, base);
}

#include "drm_structs.inc"

struct nv_rs_drm_device {
	struct nv_rs_kms_device *kms_dev;
	struct pci_dev *pdev;
	u32 num_heads;
	u32 num_connectors;
	struct nv_rs_drm_connector connectors[NV_RS_KMS_MAX_CONNECTORS];
};

static void nv_rs_fill_commit_audio_eld(struct nv_rs_drm_connector *nv_conn,
					struct nv_rs_kms_head_commit *commit)
{
	(void)nv_conn; (void)commit;
}
static int nv_rs_drm_commit_head_retry(struct nv_rs_drm_device *nv_dev,
				       struct nv_rs_kms_head_commit *commit)
{
	(void)nv_dev; (void)commit;
	return mock_drm_commit_rc;
}
static void nv_rs_crtc_swap_hw_fb(struct drm_framebuffer **slot,
				  struct drm_framebuffer *new_fb,
				  struct drm_framebuffer **put_out)
{
	*put_out = *slot;
	*slot = new_fb;
}
static void nv_rs_crtc_release_quiesce_fbs(struct nv_rs_drm_crtc *nv_crtc) { (void)nv_crtc; }
static void nv_rs_crtc_schedule_retire_quiesce_fbs(
	struct nv_rs_drm_crtc *nv_crtc,
	bool prim_sub, struct drm_framebuffer **put_prim, u64 prim_seq,
	bool cur_sub, struct drm_framebuffer **put_cur, u64 cur_seq,
	u64 hw_vblank_seq)
{
	(void)nv_crtc; (void)prim_sub; (void)put_prim; (void)prim_seq;
	(void)cur_sub; (void)put_cur; (void)cur_seq; (void)hw_vblank_seq;
}
static void nv_rs_crtc_retain_quiesce_fbs(
	struct nv_rs_drm_crtc *nv_crtc,
	struct drm_framebuffer *old_primary, struct drm_framebuffer *sub_primary,
	struct drm_framebuffer *old_cursor, struct drm_framebuffer *sub_cursor)
{
	(void)nv_crtc; (void)old_primary; (void)sub_primary;
	(void)old_cursor; (void)sub_cursor;
}

#include "drm_funcs.inc"

/* ---- Helpers ---- */
static void init_test_kms_device(struct nv_rs_kms_device *dev, u32 core_class, u32 win_class)
{
	memset(dev, 0, sizeof(*dev));
	dev->refcount = 1U;
	dev->gpu_id = 1U;
	dev->rm_open = true;
	dev->has_physical_connectors = true;
	dev->connector_probe_ok = true;
	dev->num_heads = 4U;
	dev->caps.gpu_id = 1U;
	dev->caps.display_present = 1U;
	dev->caps.max_heads = 4U;
	dev->caps.max_sors = 4U;
	dev->caps.max_windows = 8U;
	u32 arch_base = core_class & 0xfff0U;
	dev->caps.disp_class = arch_base;
	dev->caps.sf_user_class = arch_base + 1U;
	dev->caps.core_channel_class = core_class;
	dev->caps.window_channel_class = win_class;
	dev->caps.cursor_channel_class = arch_base + 0xaU;
	dev->disp_bar0 = mock_bar0;
	dev->disp_fe = mock_fe;
	dev->hotplug_irq_slot = -1;
	INIT_LIST_HEAD(&dev->link);
	INIT_LIST_HEAD(&dev->closing_link);
	INIT_LIST_HEAD(&dev->mem_list);
	INIT_LIST_HEAD(&dev->retained_mem_list);
	INIT_LIST_HEAD(&dev->retained_scanout_mems);
	INIT_LIST_HEAD(&dev->retained_prime_pins);
	for (u32 i = 0U; i < NV_RS_KMS_MAX_HEADS; i++) {
		dev->heads[i].dev = dev;
		dev->heads[i].head = i;
		dev->heads[i].vblank_irq_slot = -1;
		INIT_LIST_HEAD(&dev->heads[i].vblank_waiters);
	}
}

static int find_pb_write(u32 ch, u32 method, u32 start_idx)
{
	for (u32 i = start_idx; i < pb_writes_n; i++) {
		if (pb_writes[i].ch == ch && pb_writes[i].method == method)
			return (int)i;
	}
	return -1;
}

static int find_rm_ctrl(u32 cmd, u32 start_idx)
{
	for (u32 i = start_idx; i < ev_log_n; i++) {
		if (ev_log[i].kind == EV_RM_CONTROL && ev_log[i].a1 == cmd)
			return (int)i;
	}
	return -1;
}

/* ---- Test 1: C57D ASSEMBLY-only init & post-alloc GOP quiesce ---- */
static void test_c57d_init_and_gop_quiesce(void)
{
	struct nv_rs_kms_device dev;

	/* 1a. Clean C57D init (inactive heads, including cold-reset r08=0U on VFIO/secondary GPUs):
	 * pre-alloc Core push emits notifier, per-head 0x0220=0xff / 0x0224=0, and window bounds,
	 * with NO WIN_SET_CTRL owner change and NO CORE_UPDATE before win/cursor allocation.
	 * r08=0U alone must NOT trigger kms_quiesce_boot_firmware_scanout(). */
	reset_mocks();
	init_test_kms_device(&dev, 0xc57dU, 0xc57eU);

	kms_init_rm_display_session(&dev);
	assert(dev.hw_channels_ready);
	assert(dev.core_ch_ready);
	assert(dev.ca_boot_dpy == 0U);

	int idx = find_pb_write(0xffU, NVDISP_CORE_SET_CONTEXT_DMA_NOTIFIER, 0U);
	assert(idx >= 0 && pb_writes[idx].data == NV_KMS_H_SYNC_PB_CTX);
	for (u32 hh = 0U; hh < 4U; hh++) {
		u32 base = 0x2000U + hh * 0x400U;
		int i220 = find_pb_write(0xffU, base + 0x0220U, 0U);
		int i224 = find_pb_write(0xffU, base + 0x0224U, 0U);
		assert(i220 >= 0 && pb_writes[i220].data == 0x000000ffU);
		assert(i224 >= 0 && pb_writes[i224].data == 0x00000000U);
	}
	for (u32 b = 0U; b < 8U; b++) {
		u32 wbase = 0x1000U + b * 0x80U;
		assert(find_pb_write(0xffU, wbase, 0U) == -1);
		int iusage = find_pb_write(0xffU, wbase + 0x10U, 0U);
		assert(iusage >= 0 && pb_writes[iusage].data == 0x00117fffU);
	}
	assert(find_pb_write(0xffU, 0x0218U, 0U) == -1);
	assert(find_pb_write(0xffU, 0x021cU, 0U) == -1);
	assert(find_pb_write(0xffU, NVDISP_CORE_UPDATE, 0U) == -1);
	assert(mock_bar0[0x0004U >> 2] == dev.core_put); /* Core waited idle */

	/* 1b. C57D init with active UEFI GOP scanout on head 0 / SOR[1] / WIN[0] and
	 * GOP assigning WIN[1] to head 0: blanks WIN[0] FIRST (before any Core UPDATE),
	 * detaches SOR[1] & HEAD[0] with 0x218/0x21c cleared, and THEN normalizes WIN[1]
	 * ownership from 0 -> 1 once all heads are detached. */
	reset_mocks();
	init_test_kms_device(&dev, 0xc57dU, 0xc57eU);
	mock_boot_display_mask = 0x2000U;
	mock_bar0[(0x0300U + 1U * 0x20U) >> 2] = 0x00000901U; /* SOR[1] DP_B -> head 0 */
	mock_bar0[(0x2000U + 0U * 0x400U + 0x08U) >> 2] = 0x0U;
	mock_bar0[(0x2000U + 0U * 0x400U + 0x20U) >> 2] = 0x2000U;
	for (u32 h = 1U; h < 4U; h++)
		mock_bar0[(0x2000U + h * 0x400U + 0x08U) >> 2] = 0x180U;
	mock_bar0[(0x1000U + 0U * 0x80U) >> 2] = 0U; /* WIN[0] -> head 0 */
	mock_bar0[(0x1000U + 1U * 0x80U) >> 2] = 0U; /* GOP WIN[1] -> head 0 */
	mock_bar0[(0x1000U + 2U * 0x80U) >> 2] = 1U;
	mock_bar0[(0x1000U + 3U * 0x80U) >> 2] = 1U;
	mock_bar0[(0x10800U + 0U * 0x1000U + 0x0240U) >> 2] = 0xfeed0001U; /* WIN[0] ARMED ISO0 */

	kms_init_rm_display_session(&dev);
	assert(dev.ca_boot_dpy == 0U);
	int iwin_iso_ctx = find_pb_write(0U, NVDISP_WIN_SET_CTX_DMA_ISO0, 0U);
	int iwin_iso_off = find_pb_write(0U, NVDISP_WIN_SET_OFFSET_ISO0, 0U);
	int iwin_ctrl = find_pb_write(0U, NVDISP_WIN_SET_CONTROL, 0U);
	int iwin_upd = find_pb_write(0U, NVDISP_WIN_UPDATE, 0U);
	int i_first_core_upd = find_pb_write(0xffU, NVDISP_CORE_UPDATE, 0U);
	assert(iwin_iso_ctx >= 0 && pb_writes[iwin_iso_ctx].data == 0U);
	assert(iwin_iso_off >= 0 && pb_writes[iwin_iso_off].data == 0U);
	assert(iwin_ctrl >= 0 && pb_writes[iwin_ctrl].data == 0U);
	assert(iwin_upd >= 0 && pb_writes[iwin_upd].data == 0U);
	assert(i_first_core_upd > iwin_upd); /* WIN blank completes BEFORE any Core UPDATE */
	int isor = find_pb_write(0xffU, 0x0320U, (u32)iwin_upd);
	assert(isor >= 0 && pb_writes[isor].data == 0U && isor < i_first_core_upd);
	int icur_ctrl = find_pb_write(0xffU, 0x2000U + NVDISP_HEAD_SET_CTRL_CURSOR, (u32)iwin_upd);
	assert(icur_ctrl >= 0 && pb_writes[icur_ctrl].data == 0xcfU);
	int idpy = find_pb_write(0xffU, 0x2020U, (u32)iwin_upd);
	assert(idpy >= 0 && pb_writes[idpy].data == 0U && idpy < i_first_core_upd);
	int iq_218 = find_pb_write(0xffU, 0x0218U, (u32)iwin_upd);
	int iq_21c = find_pb_write(0xffU, 0x021cU, (u32)iwin_upd);
	assert(iq_218 >= 0 && iq_218 < i_first_core_upd);
	assert(iq_21c >= 0 && iq_21c < i_first_core_upd);
	/* Step 3 normalizes WIN[1] owner from 0 -> 1 after the detach CORE_UPDATE. */
	int iwin1_norm = find_pb_write(0xffU, 0x1080U, (u32)i_first_core_upd + 1U);
	assert(iwin1_norm >= 0 && pb_writes[iwin1_norm].data == 1U);

	/* 1b-refuse. Active GOP WIN[0] with win_ready[0]==false: kms_hw_blank_window_sync()
	 * returns false and kms_quiesce_boot_firmware_scanout() refuses to detach head 0 / SOR[1]. */
	reset_mocks();
	init_test_kms_device(&dev, 0xc57dU, 0xc57eU);
	dev.core_pb.cpu_va = mock_core_pb_ring;
	dev.core_pb.size = NVDISP_PB_RING_BYTES;
	dev.hw_channels_ready = true;
	dev.win_ready[0] = false;
	mock_bar0[(0x0300U + 1U * 0x20U) >> 2] = 0x00000901U;
	mock_bar0[(0x2000U + 0x20U) >> 2] = 0x2000U;
	mock_bar0[(0x1000U + 0U * 0x80U) >> 2] = 0U;
	mock_bar0[(0x10800U + 0U * 0x1000U + 0x0240U) >> 2] = 0xfeed0001U;
	assert(!kms_hw_blank_window_sync(&dev, 0U, mock_bar0 + (0x10000U >> 2)));
	kms_quiesce_boot_firmware_scanout(&dev, 4U);
	assert(find_pb_write(0xffU, 0x0320U, 0U) == -1);
	assert(find_pb_write(0xffU, 0x2020U, 0U) == -1);
	assert(find_pb_write(0xffU, NVDISP_CORE_UPDATE, 0U) == -1);

	/* 1c. Verify stride 0x400 on C57D vs 0x800 on C97D in kms_quiesce_boot_firmware_scanout(). */
	reset_mocks();
	init_test_kms_device(&dev, 0xc57dU, 0xc57eU);
	dev.core_pb.cpu_va = mock_core_pb_ring;
	dev.core_pb.size = NVDISP_PB_RING_BYTES;
	dev.hw_channels_ready = true;
	for (u32 h = 0U; h < 4U; h++)
		mock_bar0[(0x2000U + h * 0x400U + 0x08U) >> 2] = 0x180U;
	mock_bar0[(0x2000U + 2U * 0x400U + 0x20U) >> 2] = 0x0800U; /* Head 2 at 0x2800 */
	kms_quiesce_boot_firmware_scanout(&dev, 4U);
	assert(find_pb_write(0xffU, 0x2820U, 0U) >= 0);

	reset_mocks();
	mock_core_is_c9 = true;
	init_test_kms_device(&dev, 0xc97dU, 0xc97eU);
	dev.core_pb.cpu_va = mock_core_pb_ring;
	dev.core_pb.size = NVDISP_PB_RING_BYTES;
	dev.hw_channels_ready = true;
	for (u32 h = 0U; h < 4U; h++)
		mock_bar0[(0x2000U + h * 0x800U + 0x08U) >> 2] = 0x180U;
	mock_bar0[(0x2000U + 2U * 0x800U + 0x20U) >> 2] = 0x0800U; /* Head 2 at 0x3000 */
	kms_quiesce_boot_firmware_scanout(&dev, 4U);
	assert(find_pb_write(0xffU, 0x3020U, 0U) >= 0);
}

/* ---- Test 2: DP wake/power-on ordering, flush skip, 0x4000 fallback, Core idle wait ---- */
static void test_dp_train_and_core_wait(void)
{
	struct nv_rs_kms_device dev;
	struct nv_rs_kms_memory fb_mem;
	struct nv_rs_kms_head_commit commit;
	void __iomem *wait_win_ctrl = NULL;
	u32 wait_win_put = 0U;

	/* 2a. kms_hw_commit_head() on DP-3 (0x800):
	 * - DP monitor power-on routes to DPCD 0x600=1 wake (never 0x00730295) BEFORE DP_CTRL (0x00731343)
	 * - Unattached SOR (SOR_SET_CTRL & 0xff == 0) skips 0x50700457 (SET_SOR_FLUSH_MODE)
	 * - Waits for Core idle before marking hw_active=true, programming ELD, or queuing Window flip */
	reset_mocks();
	init_test_kms_device(&dev, 0xc57dU, 0xc57eU);
	dev.h_client = 0xc1d00001U;
	dev.rm_disp_ready = true;
	dev.hw_channels_ready = true;
	dev.core_ch_ready = true;
	dev.core_pb.cpu_va = mock_core_pb_ring;
	dev.core_pb.size = NVDISP_PB_RING_BYTES;
	dev.win_ready[0] = true;
	dev.win_pb[0].cpu_va = mock_win_pb_ring[0];
	dev.win_pb[0].size = NVDISP_PB_RING_BYTES;
	dev.heads[0].vblank_irq_slot = 0;

	mock_or_type = 2U;
	mock_or_proto = NVDISP_SOR_PROTO_DP_A;
	mock_dpcd_600_val = 0x02U; /* Sink asleep in D3 */
	mock_sor_assign_mask = 0x0800U;
	mock_sor_assign_idx = 0U;
	/* SOR[0] unattached (0x0) in BAR0 */

	memset(&fb_mem, 0, sizeof(fb_mem));
	fb_mem.handle_id = 1ULL;
	fb_mem.rm_ctxdma_handle = 0xface0001U;

	memset(&commit, 0, sizeof(commit));
	commit.head = 0U;
	commit.enable = 1U;
	commit.dpy_id = 0x0800U;
	commit.connector_type = NV_RS_KMS_CONN_DP;
	commit.sor_index = 0U;
	commit.primary_mem = &fb_mem;
	commit.fb_width = 2560U;
	commit.fb_height = 1440U;
	commit.fb_pitch = 2560U * 4U;
	commit.fb_format = NV_DRM_FMT_XRGB8888;
	commit.mode.pixel_clock_khz = 241500U;
	commit.mode.hdisplay = 2560U;
	commit.mode.hsync_start = 2608U;
	commit.mode.hsync_end = 2640U;
	commit.mode.htotal = 2720U;
	commit.mode.vdisplay = 1440U;
	commit.mode.vsync_start = 1443U;
	commit.mode.vsync_end = 1448U;
	commit.mode.vtotal = 1481U;
	commit.audio_eld_len = 24U;
	commit.audio_max_freq = 3U;

	int rc = kms_hw_commit_head(&dev, &commit, &wait_win_ctrl, &wait_win_put);
	assert(rc == 0);
	assert(dev.heads[0].hw_active);
	assert(commit.primary_submitted == 1U);
	assert(mock_dpcd_600_val == 0x01U);

	int idx_pwr = find_rm_ctrl(NV0073_CMD_SPECIFIC_SET_MONITOR_POWER, 0U);
	int idx_aux_wake_wr = -1;
	for (u32 i = 0U; i < ev_log_n; i++) {
		if (ev_log[i].kind == EV_RM_CONTROL && ev_log[i].a1 == NV0073_CMD_DP_AUXCH_CTRL &&
		    ev_log[i].payload_words[3] == 0x08U && ev_log[i].payload_words[4] == 0x00600U) {
			idx_aux_wake_wr = (int)i;
			break;
		}
	}
	int idx_dp_ctrl = find_rm_ctrl(NV0073_CMD_DP_CTRL, 0U);
	int idx_flush = find_rm_ctrl(NV5070_CMD_SET_SOR_FLUSH_MODE, 0U);
	int idx_eld = find_rm_ctrl(NV0073_CMD_DFP_SET_ELD_AUDIO_CAPS, 0U);
	int idx_core_kick = -1;
	int idx_win_kick = -1;
	for (u32 i = 0U; i < ev_log_n; i++) {
		if (ev_log[i].kind == EV_CORE_KICKOFF && idx_core_kick < 0)
			idx_core_kick = (int)i;
		if (ev_log[i].kind == EV_WIN_KICKOFF && idx_win_kick < 0)
			idx_win_kick = (int)i;
	}
	assert(idx_pwr == -1); /* Native DP MUST NOT send 0x00730295 */
	assert(idx_aux_wake_wr >= 0 && idx_dp_ctrl >= 0);
	assert(idx_aux_wake_wr < idx_dp_ctrl);
	assert(idx_flush == -1); /* Unattached SOR MUST skip SET_SOR_FLUSH_MODE */
	assert(idx_core_kick >= 0 && idx_eld > idx_core_kick && idx_win_kick > idx_core_kick);

	/* 2b. Attached SOR: issues SET_SOR_FLUSH_MODE enter (bEnable=1, bImmediate=0),
	 * retains 0x4000 FALLBACK_CONFIG_TRUE on DP_CTRL retry (never 0x800),
	 * and exits with bEnable=0, bImmediate=1. */
	reset_mocks();
	init_test_kms_device(&dev, 0xc57dU, 0xc57eU);
	dev.h_client = 0xc1d00001U;
	dev.disp_bar0 = mock_bar0;
	mock_bar0[(0x0300U + 1U * 0x20U) >> 2] = 0x00000901U; /* SOR[1] attached to head 0 */
	mock_dpcd_600_val = 0x02U;
	mock_dp_ctrl_fail_once = 1U;

	struct nv_rs_dp_link_prep prep;
	struct nv_rs_dp_dsc_plan plan;
	assert(kms_dp_prepare_link_gsp(&dev, 0x2000U, 1U, &commit.mode,
				       (u64)commit.mode.pixel_clock_khz * 1000ULL,
				       false, &prep, &plan));
	assert(mock_dpcd_600_val == 0x01U);
	assert(kms_train_dp_link_prepared_gsp(&dev, 0x2000U, 1U, 0U, NVDISP_SOR_PROTO_DP_B,
					      &commit.mode,
					      (u64)commit.mode.pixel_clock_khz * 1000ULL,
					      false, false, &prep, &plan));
	int f_enter = find_rm_ctrl(NV5070_CMD_SET_SOR_FLUSH_MODE, 0U);
	assert(f_enter >= 0);
	assert(((const u8 *)ev_log[f_enter].payload_words)[8] == 1U);
	assert(((const u8 *)ev_log[f_enter].payload_words)[9] == 0U);
	int d1 = find_rm_ctrl(NV0073_CMD_DP_CTRL, (u32)f_enter + 1U);
	int d2 = find_rm_ctrl(NV0073_CMD_DP_CTRL, (u32)d1 + 1U);
	int f_exit = find_rm_ctrl(NV5070_CMD_SET_SOR_FLUSH_MODE, (u32)d2 + 1U);
	assert(d1 >= 0 && d2 > d1 && f_exit > d2);
	assert(ev_log[d1].payload_words[2] == 0x00000083U);
	assert(ev_log[d2].payload_words[2] == 0x00004083U); /* FALLBACK_CONFIG_TRUE, NOT 0x800 */
	assert((ev_log[d2].payload_words[2] & 0x00000800U) == 0U);
	assert(((const u8 *)ev_log[f_exit].payload_words)[8] == 0U);
	assert(((const u8 *)ev_log[f_exit].payload_words)[9] == 1U); /* bImmediate=1 */

	/* 2c. Core modeset idle timeout: keeps hw_active=false, sets hw_detach_pending=true,
	 * returns -ETIMEDOUT, and does NOT program ELD or queue Window 0 flips. */
	reset_mocks();
	init_test_kms_device(&dev, 0xc57dU, 0xc57eU);
	dev.h_client = 0xc1d00001U;
	dev.rm_disp_ready = true;
	dev.hw_channels_ready = true;
	dev.core_ch_ready = true;
	dev.core_pb.cpu_va = mock_core_pb_ring;
	dev.core_pb.size = NVDISP_PB_RING_BYTES;
	dev.win_ready[0] = true;
	dev.win_pb[0].cpu_va = mock_win_pb_ring[0];
	dev.win_pb[0].size = NVDISP_PB_RING_BYTES;
	dev.heads[0].vblank_irq_slot = 0;
	mock_core_advance_get_on_kickoff = false;
	mock_core_stall_at_get = 0x160U;

	u32 win_put_before = dev.win_put[0];
	rc = kms_hw_commit_head(&dev, &commit, &wait_win_ctrl, &wait_win_put);
	assert(rc == -ETIMEDOUT);
	assert(!dev.heads[0].hw_active);
	assert(dev.heads[0].hw_detach_pending);
	assert(dev.heads[0].hw_scanout_armed);
	assert(commit.primary_submitted == 0U);
	assert(dev.win_put[0] == win_put_before);
	assert(find_rm_ctrl(NV0073_CMD_DFP_SET_ELD_AUDIO_CAPS, 0U) == -1);
	for (u32 i = 0U; i < ev_log_n; i++)
		assert(ev_log[i].kind != EV_WIN_KICKOFF);

	/* 2d. DSC Core modeset idle timeout: MUST preserve hw_dsc_enabled=true and
	 * hw_scanout_armed=true (never clear sink DPCD 0x160=0 while Core may still
	 * be clocking compressed pixels). */
	reset_mocks();
	init_test_kms_device(&dev, 0xc57dU, 0xc57eU);
	dev.h_client = 0xc1d00001U;
	dev.rm_disp_ready = true;
	dev.hw_channels_ready = true;
	dev.core_ch_ready = true;
	dev.core_pb.cpu_va = mock_core_pb_ring;
	dev.core_pb.size = NVDISP_PB_RING_BYTES;
	dev.win_ready[0] = true;
	dev.win_pb[0].cpu_va = mock_win_pb_ring[0];
	dev.win_pb[0].size = NVDISP_PB_RING_BYTES;
	dev.heads[0].vblank_irq_slot = 0;
	mock_sor_assign_mask = 0x0800U;
	mock_sor_assign_idx = 0U;
	mock_dsc_plan_enable = true;
	mock_core_advance_get_on_kickoff = false;
	mock_core_stall_at_get = 0x160U;
	commit.mode.hdisplay = 3840U;
	commit.mode.hsync_start = 3888U;
	commit.mode.hsync_end = 3920U;
	commit.mode.htotal = 4000U;
	commit.mode.vdisplay = 2160U;
	commit.mode.vsync_start = 2163U;
	commit.mode.vsync_end = 2168U;
	commit.mode.vtotal = 2222U;
	commit.mode.pixel_clock_khz = 1000000U;
	commit.fb_width = 3840U;
	commit.fb_height = 2160U;
	commit.fb_pitch = 3840U * 4U;

	rc = kms_hw_commit_head(&dev, &commit, &wait_win_ctrl, &wait_win_put);
	assert(rc == -ETIMEDOUT);
	assert(!dev.heads[0].hw_active);
	assert(dev.heads[0].hw_detach_pending);
	assert(dev.heads[0].hw_scanout_armed);
	assert(dev.heads[0].hw_dsc_enabled);
	assert(dev.heads[0].hw_dsc_plan.dsc_enabled == 1U);
	assert((kms_dp_pending_dsc_mask(&dev) & commit.dpy_id) != 0U);
	assert(mock_dpcd_160_writes == 1U && mock_dpcd_160_last == 0x01U);

	/* 2e-i. DP disable (enable=0) powers down via DPCD 0x00600=0x02 without 0x00730295. */
	reset_mocks();
	init_test_kms_device(&dev, 0xc57dU, 0xc57eU);
	dev.h_client = 0xc1d00001U;
	dev.rm_disp_ready = true;
	dev.hw_channels_ready = true;
	dev.core_ch_ready = true;
	dev.core_pb.cpu_va = mock_core_pb_ring;
	dev.core_pb.size = NVDISP_PB_RING_BYTES;
	dev.win_ready[0] = true;
	dev.win_pb[0].cpu_va = mock_win_pb_ring[0];
	dev.win_pb[0].size = NVDISP_PB_RING_BYTES;
	dev.heads[0].hw_active = true;
	dev.heads[0].hw_scanout_armed = true;
	dev.heads[0].hw_dpy_id = 0x2000U;
	dev.heads[0].hw_sor = 1U;
	dev.heads[0].hw_sor_proto = NVDISP_SOR_PROTO_DP_B;
	mock_or_type = 2U;
	mock_or_proto = NVDISP_SOR_PROTO_DP_B;
	mock_dpcd_600_val = 0x01U;
	memset(&commit, 0, sizeof(commit));
	commit.head = 0U;
	commit.enable = 0U;
	rc = kms_hw_commit_head(&dev, &commit, &wait_win_ctrl, &wait_win_put);
	assert(rc == 0);
	assert(mock_dpcd_600_val == 0x02U);
	assert(find_rm_ctrl(NV0073_CMD_SPECIFIC_SET_MONITOR_POWER, 0U) == -1);
	assert(dev.dsc_pending_power_off_mask == 0U);
	assert(dev.heads[0].hw_pending_cleanup_dpy_mask == 0U);

	/* 2e-ii. DP 1.0 sink (DPCD rev < 0x11) lacking 0x00600 returns 0 for off and on. */
	reset_mocks();
	init_test_kms_device(&dev, 0xc57dU, 0xc57eU);
	dev.h_client = 0xc1d00001U;
	mock_or_type = 2U;
	mock_or_proto = NVDISP_SOR_PROTO_DP_A;
	mock_dp_aux_600_fail = true;
	mock_dpcd_00_rev = 0x10U;
	assert(kms_set_monitor_power_gsp(&dev, 0x0800U, false) == 0);
	assert(kms_set_monitor_power_gsp(&dev, 0x0800U, true) == 0);

	/* 2e-iii. DP 1.4 sink or dead AUX returns -EIO when 0x00600 write fails. */
	reset_mocks();
	init_test_kms_device(&dev, 0xc57dU, 0xc57eU);
	dev.h_client = 0xc1d00001U;
	mock_or_type = 2U;
	mock_or_proto = NVDISP_SOR_PROTO_DP_A;
	mock_dp_aux_600_fail = true;
	mock_dpcd_00_rev = 0x14U;
	mock_dp_aux_00_fail = false;
	assert(kms_set_monitor_power_gsp(&dev, 0x0800U, false) == -EIO);
	mock_dp_aux_00_fail = true;
	assert(kms_set_monitor_power_gsp(&dev, 0x0800U, false) == -EIO);

	/* 2e-iv. Non-DP HDMI / passive DP++ TMDS still uses 0x00730295 and never DP AUX. */
	reset_mocks();
	init_test_kms_device(&dev, 0xc57dU, 0xc57eU);
	dev.h_client = 0xc1d00001U;
	mock_or_type = 2U;
	mock_or_proto = NVDISP_SOR_PROTO_SINGLE_TMDS_A;
	assert(kms_set_monitor_power_gsp(&dev, 0x0400U, true) == 0);
	assert(kms_set_monitor_power_gsp(&dev, 0x0400U, false) == 0);
	assert(find_rm_ctrl(NV0073_CMD_DP_AUXCH_CTRL, 0U) == -1);
	{
		int idx_on = find_rm_ctrl(NV0073_CMD_SPECIFIC_SET_MONITOR_POWER, 0U);
		assert(idx_on >= 0);
		assert(ev_log[idx_on].payload_words[1] == 0x0400U);
		assert(ev_log[idx_on].payload_words[2] == 1U);
		int idx_off = find_rm_ctrl(NV0073_CMD_SPECIFIC_SET_MONITOR_POWER, (u32)idx_on + 1U);
		assert(idx_off >= 0);
		assert(ev_log[idx_off].payload_words[1] == 0x0400U);
		assert(ev_log[idx_off].payload_words[2] == 0U);
	}
}

/* ---- Test 3: kms_get_crc32() on C57D returns -ENODEV when !hw_active ---- */
static void test_c57d_crc32_inactive_head(void)
{
	struct nv_rs_kms_device dev;
	u32 comp = 0U, rg = 0U, out = 0U;

	reset_mocks();
	init_test_kms_device(&dev, 0xc57dU, 0xc57eU);
	dev.hw_channels_ready = true;
	dev.heads[0].crc_notifier_ready = true;
	dev.heads[0].crc_notifier_buf.cpu_va = mock_crc_notifier_words[0];
	dev.heads[0].hw_active = false;
	mock_crc_notifier_words[0][0] = 0x12345678U;

	assert(kms_get_crc32(&dev, 0U, &comp, &rg, &out) == -ENODEV);
	assert(mock_decode_crc_calls == 0U);
	assert(comp == 0U && rg == 0U && out == 0U);

	dev.heads[0].hw_active = true;
	assert(kms_get_crc32(&dev, 0U, &comp, &rg, &out) == 0);
	assert(mock_decode_crc_calls == 1U);
	assert(comp == 0x12345678U);

	/* C97D also returns -ENODEV when !hw_active and -EOPNOTSUPP when active. */
	init_test_kms_device(&dev, 0xc97dU, 0xc97eU);
	dev.hw_channels_ready = true;
	dev.heads[0].hw_active = false;
	assert(kms_get_crc32(&dev, 0U, &comp, &rg, &out) == -ENODEV);
	dev.heads[0].hw_active = true;
	assert(kms_get_crc32(&dev, 0U, &comp, &rg, &out) == -EOPNOTSUPP);
}

/* ---- Test 4: nv_rs_crtc_atomic_flush() on failed commit (commit_rc != 0) ---- */
static void test_drm_atomic_flush_failed_commit(void)
{
	struct nv_rs_kms_device kms_dev;
	struct nv_rs_drm_device nv_dev;
	struct drm_device drm_dev;
	struct drm_plane primary, cursor;
	struct drm_plane_state ps, cs;
	struct drm_crtc_state crtc_state;
	struct nv_rs_drm_crtc nv_crtc;
	struct drm_pending_vblank_event ev;
	struct completion ev_comp;
	struct drm_crtc_commit commit;
	nv_rs_drm_atomic_state_t state;

	memset(&kms_dev, 0, sizeof(kms_dev));
	memset(&nv_dev, 0, sizeof(nv_dev));
	memset(&drm_dev, 0, sizeof(drm_dev));
	memset(&primary, 0, sizeof(primary));
	memset(&cursor, 0, sizeof(cursor));
	memset(&ps, 0, sizeof(ps));
	memset(&cs, 0, sizeof(cs));
	memset(&nv_crtc, 0, sizeof(nv_crtc));

	drm_dev.nv = &nv_dev;
	nv_dev.kms_dev = &kms_dev;
	nv_crtc.base.dev = &drm_dev;
	nv_crtc.base.primary = &primary;
	nv_crtc.base.cursor = &cursor;
	nv_crtc.head = 0U;
	primary.state = &ps;
	cursor.state = &cs;
	state.new_crtc_state = &crtc_state;
	state.primary_plane = &primary;
	state.cursor_plane = &cursor;

	/* 4a. Failed commit (-EIO): sends event immediately (signaling OUT_FENCE_PTR and
	 * flip_done without arming a dead hardware vblank or leaking an unsignaled fence). */
	memset(&crtc_state, 0, sizeof(crtc_state));
	memset(&ev, 0, sizeof(ev));
	memset(&ev_comp, 0, sizeof(ev_comp));
	memset(&commit, 0, sizeof(commit));
	crtc_state.active = true;
	crtc_state.event = &ev;
	crtc_state.commit = &commit;
	ev.base.completion = &ev_comp;
	spy_vblank_get_calls = 0U;
	spy_arm_vblank_calls = 0U;
	spy_send_vblank_calls = 0U;
	mock_drm_commit_rc = -EIO;
	mock_drm_vblank_get_rc = 0;

	nv_rs_crtc_atomic_flush(&nv_crtc.base, &state);
	assert(spy_vblank_get_calls == 0U);
	assert(spy_arm_vblank_calls == 0U);
	assert(spy_send_vblank_calls == 1U);
	assert(crtc_state.event == NULL);

	/* 4b. Failed commit (-ETIMEDOUT) with event == NULL: does not arm or send. */
	memset(&crtc_state, 0, sizeof(crtc_state));
	memset(&commit, 0, sizeof(commit));
	crtc_state.active = true;
	crtc_state.event = NULL;
	crtc_state.commit = &commit;
	spy_vblank_get_calls = 0U;
	spy_arm_vblank_calls = 0U;
	spy_send_vblank_calls = 0U;
	mock_drm_commit_rc = -ETIMEDOUT;

	nv_rs_crtc_atomic_flush(&nv_crtc.base, &state);
	assert(spy_vblank_get_calls == 0U && spy_arm_vblank_calls == 0U &&
	       spy_send_vblank_calls == 0U);

	/* 4c. Successful commit (commit_rc == 0) still arms vblank normally. */
	memset(&crtc_state, 0, sizeof(crtc_state));
	memset(&ev, 0, sizeof(ev));
	crtc_state.active = true;
	crtc_state.event = &ev;
	spy_vblank_get_calls = 0U;
	spy_arm_vblank_calls = 0U;
	spy_send_vblank_calls = 0U;
	mock_drm_commit_rc = 0;
	mock_drm_vblank_get_rc = 0;

	nv_rs_crtc_atomic_flush(&nv_crtc.base, &state);
	assert(spy_vblank_get_calls == 1U && spy_arm_vblank_calls == 1U &&
	       spy_send_vblank_calls == 0U);
	assert(crtc_state.event == NULL);
}

/* ---- Test 5: kms_close_device_locked() teardown ordering ---- */
static void test_teardown_order(void)
{
	struct nv_rs_kms_device *dev;

	/* 5a. Undrained channels: never zero FE_PBCLIENT (0x10010/0x10014), never invoke
	 * misidentified 0x50700117 (SET_RMFREE_FLAGS), unmap MMIO before detach/RmFree, and
	 * free pushbuffer DMA only AFTER RmFree. */
	reset_mocks();
	dev = calloc(1, sizeof(*dev));
	assert(dev != NULL);
	init_test_kms_device(dev, 0xc57dU, 0xc57eU);
	dev->h_client = 0xc1d00001U;
	dev->rm_disp_ready = true;
	dev->hw_channels_ready = true;
	dev->core_ch_ready = true;
	dev->core_pb.os_handle = (void *)(uintptr_t)200U;
	dev->core_pb.cpu_va = mock_core_pb_ring;
	dev->core_pb.size = NVDISP_PB_RING_BYTES;
	dev->core_put = 0x228U;
	dev->notify_pb.os_handle = (void *)(uintptr_t)201U;
	dev->notify_pb.size = NVDISP_NOTIFIER_SIZE;
	for (u32 i = 0U; i < 4U; i++) {
		dev->win_ready[i] = true;
		dev->cursor_ready[i] = true;
		dev->win_pb[i].os_handle = (void *)(uintptr_t)(210U + i);
		dev->win_pb[i].cpu_va = mock_win_pb_ring[i];
		dev->win_pb[i].size = NVDISP_PB_RING_BYTES;
	}
	dev->win_put[0] = 0xb0U;
	mock_bar0[0x0004U >> 2] = 0x160U; /* Core stalled != 0x228 */
	mock_bar0[(0x10000U + 0x004U) >> 2] = 0x0a0U; /* Win 0 stalled != 0xb0 */
	mock_fe[0x10010U >> 2] = 0x00000009U;
	mock_fe[0x10014U >> 2] = 0x0002aeb8U;

	kms_close_device_locked(dev); /* frees dev */

	assert(mock_fe_pbclient_writes == 0U);
	assert(mock_fe[0x10010U >> 2] == 0x00000009U);
	assert(mock_fe[0x10014U >> 2] == 0x0002aeb8U);
	assert(find_rm_ctrl(0x50700117U, 0U) == -1);

	int idx_unmap_fe = -1, idx_unmap_bar0 = -1;
	int idx_first_detach = -1, idx_first_free = -1, idx_last_free = -1, idx_first_dma = -1;
	u32 freed_cursor_mask = 0U, freed_win_mask = 0U;
	bool freed_core = false;
	for (u32 i = 0U; i < ev_log_n; i++) {
		if (ev_log[i].kind == EV_IOUNMAP_FE)
			idx_unmap_fe = (int)i;
		else if (ev_log[i].kind == EV_IOUNMAP_BAR0)
			idx_unmap_bar0 = (int)i;
		else if (ev_log[i].kind == EV_DETACH_PUSHBUF && idx_first_detach < 0)
			idx_first_detach = (int)i;
		else if (ev_log[i].kind == EV_RM_FREE) {
			if (idx_first_free < 0)
				idx_first_free = (int)i;
			idx_last_free = (int)i;
			if (ev_log[i].a2 >= NV_KMS_H_CURSOR_CH_BASE &&
			    ev_log[i].a2 < NV_KMS_H_CURSOR_CH_BASE + 4U)
				freed_cursor_mask |= (1U << (ev_log[i].a2 - NV_KMS_H_CURSOR_CH_BASE));
			else if (ev_log[i].a2 >= NV_KMS_H_WIN_CH_BASE &&
				 ev_log[i].a2 < NV_KMS_H_WIN_CH_BASE + 4U)
				freed_win_mask |= (1U << (ev_log[i].a2 - NV_KMS_H_WIN_CH_BASE));
			else if (ev_log[i].a2 == NV_KMS_H_CORE_CH)
				freed_core = true;
		} else if (ev_log[i].kind == EV_DMA_FREE && idx_first_dma < 0)
			idx_first_dma = (int)i;
	}
	assert(freed_cursor_mask == 0xfU && freed_win_mask == 0xfU && freed_core);
	assert(idx_unmap_fe >= 0 && idx_unmap_bar0 > idx_unmap_fe);
	assert(idx_first_detach > idx_unmap_bar0);
	assert(idx_first_free > idx_first_detach);
	assert(idx_first_dma > idx_last_free);

	/* 5b. Cleanly drained channels: still no FE_PBCLIENT writes, no 0x50700117,
	 * and frees DMA after RmFree. */
	reset_mocks();
	dev = calloc(1, sizeof(*dev));
	assert(dev != NULL);
	init_test_kms_device(dev, 0xc57dU, 0xc57eU);
	dev->h_client = 0xc1d00001U;
	dev->rm_disp_ready = true;
	dev->hw_channels_ready = true;
	dev->core_ch_ready = true;
	dev->core_pb.os_handle = (void *)(uintptr_t)200U;
	dev->core_put = 0xc8U;
	mock_bar0[0x0004U >> 2] = 0xc8U; /* Core drained */
	mock_fe[0x10010U >> 2] = 0x00000009U;
	mock_fe[0x10014U >> 2] = 0x0002aeb8U;

	kms_close_device_locked(dev);
	assert(mock_fe_pbclient_writes == 0U);
	assert(find_rm_ctrl(0x50700117U, 0U) == -1);
	idx_last_free = -1;
	idx_first_dma = -1;
	for (u32 i = 0U; i < ev_log_n; i++) {
		if (ev_log[i].kind == EV_RM_FREE)
			idx_last_free = (int)i;
		else if (ev_log[i].kind == EV_DMA_FREE && idx_first_dma < 0)
			idx_first_dma = (int)i;
	}
	assert(idx_last_free >= 0 && idx_first_dma > idx_last_free);
}

/* ---- Test 6: Cross-gen kms_init_rm_display_session() pre-alloc assertions ---- */
static void test_cross_gen_prealloc_init(void)
{
	struct nv_rs_kms_device dev;

	/* 6a. Volta C37D (0xc37d): binds notifier ctxdma, emits window bounds,
	 * NO 0x2220/0x2224 methods, NO WIN_SET_CTRL / 0x218 / 0x21c / CORE_UPDATE. */
	reset_mocks();
	init_test_kms_device(&dev, 0xc37dU, 0xc37eU);
	kms_init_rm_display_session(&dev);
	assert(dev.hw_channels_ready && dev.core_ch_ready);
	assert(dev.ca_boot_dpy == 0U);
	{
		int inot = find_pb_write(0xffU, NVDISP_CORE_SET_CONTEXT_DMA_NOTIFIER, 0U);
		assert(inot >= 0 && pb_writes[inot].data == NV_KMS_H_SYNC_PB_CTX);
	}
	assert(find_pb_write(0xffU, NVDISP_CORE_SET_NOTIFIER_ADDR_HI, 0U) == -1);
	assert(find_pb_write(0xffU, NVDISP_CORE_SET_NOTIFIER_ADDR_LO, 0U) == -1);
	for (u32 hh = 0U; hh < 4U; hh++) {
		u32 base = 0x2000U + hh * 0x400U;
		assert(find_pb_write(0xffU, base + NVDISP_HEAD_SET_C5_INIT_220, 0U) == -1);
		assert(find_pb_write(0xffU, base + NVDISP_HEAD_SET_C5_INIT_224, 0U) == -1);
	}
	for (u32 b = 0U; b < 8U; b++) {
		u32 wbase = NVDISP_CORE_WIN_SET_CTRL_BASE + b * 0x80U;
		int ifmt = find_pb_write(0xffU, wbase + NVDISP_CORE_WIN_FMT_BOUNDS_OFF, 0U);
		int irot = find_pb_write(0xffU, wbase + NVDISP_CORE_WIN_ROTATED_FMT_BOUNDS_OFF, 0U);
		int iusage = find_pb_write(0xffU, wbase + NVDISP_CORE_WIN_USAGE_BOUNDS_OFF, 0U);
		assert(find_pb_write(0xffU, wbase, 0U) == -1);
		assert(ifmt >= 0 && pb_writes[ifmt].data == 0x0000000fU);
		assert(irot >= 0 && pb_writes[irot].data == 0x00000000U);
		assert(iusage >= 0 && pb_writes[iusage].data == 0x00117fffU);
	}
	assert(find_pb_write(0xffU, NVDISP_CORE_SET_INTERLOCK_FLAGS, 0U) == -1);
	assert(find_pb_write(0xffU, NVDISP_CORE_SET_WINDOW_INTERLOCK_FLAGS, 0U) == -1);
	assert(find_pb_write(0xffU, NVDISP_CORE_UPDATE, 0U) == -1);
	assert(mock_bar0[0x0004U >> 2] == dev.core_put);

	/* 6b. Ampere C67D (0xc67d) & Ada C77D (0xc77d): notifier ctxdma, 0x2220=0xff / 0x2224=0
	 * with 0x400 head stride + WIN_FMT_BOUNDS / ROT_FMT_BOUNDS / USAGE_BOUNDS pre-alloc,
	 * NO WIN_SET_CTRL / 0x218 / 0x21c / CORE_UPDATE. */
	static const u32 c6_c7_classes[2][2] = {
		{ 0xc67dU, 0xc67eU },
		{ 0xc77dU, 0xc77eU },
	};
	for (u32 gi = 0U; gi < 2U; gi++) {
		reset_mocks();
		init_test_kms_device(&dev, c6_c7_classes[gi][0], c6_c7_classes[gi][1]);
		kms_init_rm_display_session(&dev);
		assert(dev.hw_channels_ready && dev.core_ch_ready);
		{
			int inot = find_pb_write(0xffU, NVDISP_CORE_SET_CONTEXT_DMA_NOTIFIER, 0U);
			assert(inot >= 0 && pb_writes[inot].data == NV_KMS_H_SYNC_PB_CTX);
		}
		for (u32 hh = 0U; hh < 4U; hh++) {
			u32 base = 0x2000U + hh * 0x400U;
			int i220 = find_pb_write(0xffU, base + NVDISP_HEAD_SET_C5_INIT_220, 0U);
			int i224 = find_pb_write(0xffU, base + NVDISP_HEAD_SET_C5_INIT_224, 0U);
			assert(i220 >= 0 && pb_writes[i220].data == 0x000000ffU);
			assert(i224 >= 0 && pb_writes[i224].data == 0x00000000U);
		}
		for (u32 b = 0U; b < 8U; b++) {
			u32 wbase = NVDISP_CORE_WIN_SET_CTRL_BASE + b * 0x80U;
			int ifmt = find_pb_write(0xffU, wbase + NVDISP_CORE_WIN_FMT_BOUNDS_OFF, 0U);
			int irot = find_pb_write(0xffU, wbase + NVDISP_CORE_WIN_ROTATED_FMT_BOUNDS_OFF, 0U);
			int iusage = find_pb_write(0xffU, wbase + NVDISP_CORE_WIN_USAGE_BOUNDS_OFF, 0U);
			assert(find_pb_write(0xffU, wbase, 0U) == -1);
			assert(ifmt >= 0 && pb_writes[ifmt].data == 0x0000000fU);
			assert(irot >= 0 && pb_writes[irot].data == 0x00000000U);
			assert(iusage >= 0 && pb_writes[iusage].data == 0x00117fffU);
		}
		assert(find_pb_write(0xffU, NVDISP_CORE_SET_INTERLOCK_FLAGS, 0U) == -1);
		assert(find_pb_write(0xffU, NVDISP_CORE_SET_WINDOW_INTERLOCK_FLAGS, 0U) == -1);
		assert(find_pb_write(0xffU, NVDISP_CORE_UPDATE, 0U) == -1);
		assert(mock_bar0[0x0004U >> 2] == dev.core_put);
	}

	/* 6c. Blackwell C97D (0xc97d) & CA7D (0xca7d): emits SET_NOTIFIER_ADDR_HI/LO,
	 * NO 0x2220/0x2224, NO WIN_SET_CTRL / 0x218 / 0x21c / CORE_UPDATE. */
	static const u32 c9_ca_classes[2][2] = {
		{ 0xc97dU, 0xc97eU },
		{ 0xca7dU, 0xca7eU },
	};
	for (u32 gi = 0U; gi < 2U; gi++) {
		reset_mocks();
		mock_core_is_c9 = true;
		init_test_kms_device(&dev, c9_ca_classes[gi][0], c9_ca_classes[gi][1]);
		kms_init_rm_display_session(&dev);
		assert(dev.hw_channels_ready && dev.core_ch_ready);
		assert(find_pb_write(0xffU, NVDISP_CORE_SET_CONTEXT_DMA_NOTIFIER, 0U) == -1);
		{
			u64 addr = dev.notify_pb.dma_addr;
			u32 exp_hi = (u32)(addr >> 32);
			u32 exp_lo = ((u32)addr & ~0xfU) |
				     NVDISP_C9_ADDR_APERTURE_SYSMEM_COH |
				     NVDISP_C9_ADDR_VALID;
			int ihi = find_pb_write(0xffU, NVDISP_CORE_SET_NOTIFIER_ADDR_HI, 0U);
			int ilo = find_pb_write(0xffU, NVDISP_CORE_SET_NOTIFIER_ADDR_LO, 0U);
			assert(ihi >= 0 && pb_writes[ihi].data == exp_hi);
			assert(ilo >= 0 && pb_writes[ilo].data == exp_lo);
		}
		for (u32 hh = 0U; hh < 4U; hh++) {
			u32 b4 = 0x2000U + hh * 0x400U;
			u32 b8 = 0x2000U + hh * 0x800U;
			assert(find_pb_write(0xffU, b4 + NVDISP_HEAD_SET_C5_INIT_220, 0U) == -1);
			assert(find_pb_write(0xffU, b4 + NVDISP_HEAD_SET_C5_INIT_224, 0U) == -1);
			assert(find_pb_write(0xffU, b8 + NVDISP_HEAD_SET_C5_INIT_220, 0U) == -1);
			assert(find_pb_write(0xffU, b8 + NVDISP_HEAD_SET_C5_INIT_224, 0U) == -1);
		}
		for (u32 b = 0U; b < 8U; b++) {
			u32 wbase = NVDISP_CORE_WIN_SET_CTRL_BASE + b * 0x80U;
			int ifmt = find_pb_write(0xffU, wbase + NVDISP_CORE_WIN_FMT_BOUNDS_OFF, 0U);
			int irot = find_pb_write(0xffU, wbase + NVDISP_CORE_WIN_ROTATED_FMT_BOUNDS_OFF, 0U);
			int iusage = find_pb_write(0xffU, wbase + NVDISP_CORE_WIN_USAGE_BOUNDS_OFF, 0U);
			assert(find_pb_write(0xffU, wbase, 0U) == -1);
			assert(ifmt >= 0 && pb_writes[ifmt].data == 0x0000000fU);
			assert(irot >= 0 && pb_writes[irot].data == 0x00000000U);
			assert(iusage >= 0 && pb_writes[iusage].data == 0x00117fffU);
		}
		assert(find_pb_write(0xffU, NVDISP_CORE_SET_INTERLOCK_FLAGS, 0U) == -1);
		assert(find_pb_write(0xffU, NVDISP_CORE_SET_WINDOW_INTERLOCK_FLAGS, 0U) == -1);
		assert(find_pb_write(0xffU, NVDISP_CORE_UPDATE, 0U) == -1);
	}

	/* 6d. CA7D with active boot route: preserves ca_boot_dpy/head/sor without
	 * pre-alloc or post-alloc quiesce CORE_UPDATE / WIN_UPDATE. */
	reset_mocks();
	mock_core_is_c9 = true;
	ca_sst = true;
	mock_boot_display_mask = 0x0800U;
	mock_bar0[(NVDISP_CORE_SOR_SET_CTRL_BASE + 1U * 0x20U) >> 2] =
		(NVDISP_SOR_PROTO_DP_B << 8) | BIT(0);
	mock_bar0[(NVDISP_CORE_HEAD_BASE + 0U * 0x800U + NVDISP_HEAD_SET_DISPLAY_ID0) >> 2] = 0x0800U;
	mock_bar0[(NVDISP_WIN_ARMED_BAR0_BASE + 0U * NV_UDISP_CHANNEL_STRIDE +
		   NVDISP_WIN_SET_SURF_LO_ISO0) >> 2] = 0xfeed0001U;
	init_test_kms_device(&dev, 0xca7dU, 0xca7eU);
	kms_init_rm_display_session(&dev);
	assert(dev.hw_channels_ready && dev.core_ch_ready);
	assert(dev.ca_boot_dpy == 0x0800U);
	assert(dev.ca_boot_head == 0U);
	assert(dev.ca_boot_sor == 1U);
	assert(find_pb_write(0xffU, NVDISP_CORE_SET_NOTIFIER_ADDR_HI, 0U) >= 0);
	assert(find_pb_write(0xffU, NVDISP_CORE_SET_NOTIFIER_ADDR_LO, 0U) >= 0);
	assert(find_pb_write(0xffU, NVDISP_CORE_SOR_SET_CTRL_BASE + 1U * 0x20U, 0U) == -1);
	assert(find_pb_write(0xffU, NVDISP_CORE_UPDATE, 0U) == -1);
	assert(find_pb_write(0U, NVDISP_WIN_UPDATE, 0U) == -1);
}

/* ---- Test 7: M1 F1 kms_set_monitor_power_gsp() fallback, MST/sibling guard, unplug ---- */
static void test_f1_monitor_power_edge_cases(void)
{
	struct nv_rs_kms_device dev;

	/* 7a. OR_GET_INFO failure (st != 0) or or_type == 0 / or_proto == 0:
	 * hw_sor_proto == DP_A, dp_or_dpy_mask, and dp_conn_dpy_mask route to DPCD 0x00600,
	 * while passive DP++ TMDS (dp_conn_dpy_mask + hw_sor_proto == SINGLE_TMDS_A or
	 * non_dp_or_dpy_mask) routes to 0x00730295 and NEVER DP AUX. */
	for (u32 mode = 0U; mode < 2U; mode++) {
		u32 fail_st = (mode == 0U) ? 0x1fU : 0U; /* st != 0 vs or_type == 0 */

		/* 7a-i. hw_sor_proto == DP_A -> DPCD 0x00600 */
		reset_mocks();
		init_test_kms_device(&dev, 0xc57dU, 0xc57eU);
		dev.h_client = 0xc1d00001U;
		mock_or_get_info_st = fail_st;
		mock_dpcd_600_val = 0x02U;
		dev.heads[0].hw_dpy_id = 0x0800U;
		dev.heads[0].hw_sor_proto = NVDISP_SOR_PROTO_DP_A;
		assert(kms_set_monitor_power_gsp(&dev, 0x0800U, true) == 0);
		assert(mock_dpcd_600_val == 0x01U);
		assert(kms_set_monitor_power_gsp(&dev, 0x0800U, false) == 0);
		assert(mock_dpcd_600_val == 0x02U);
		assert(find_rm_ctrl(NV0073_CMD_SPECIFIC_SET_MONITOR_POWER, 0U) == -1);

		/* 7a-ii. dp_or_dpy_mask fallback -> DPCD 0x00600 */
		reset_mocks();
		init_test_kms_device(&dev, 0xc57dU, 0xc57eU);
		dev.h_client = 0xc1d00001U;
		mock_or_get_info_st = fail_st;
		mock_dpcd_600_val = 0x01U;
		dev.dp_or_dpy_mask = 0x0800U;
		assert(kms_set_monitor_power_gsp(&dev, 0x0800U, false) == 0);
		assert(mock_dpcd_600_val == 0x02U);
		assert(find_rm_ctrl(NV0073_CMD_SPECIFIC_SET_MONITOR_POWER, 0U) == -1);

		/* 7a-iii. dp_conn_dpy_mask fallback -> DPCD 0x00600 */
		reset_mocks();
		init_test_kms_device(&dev, 0xc57dU, 0xc57eU);
		dev.h_client = 0xc1d00001U;
		mock_or_get_info_st = fail_st;
		mock_dpcd_600_val = 0x01U;
		dev.dp_conn_dpy_mask = 0x0800U;
		assert(kms_set_monitor_power_gsp(&dev, 0x0800U, false) == 0);
		assert(mock_dpcd_600_val == 0x02U);
		assert(find_rm_ctrl(NV0073_CMD_SPECIFIC_SET_MONITOR_POWER, 0U) == -1);

		/* 7a-iv. Passive DP++ TMDS: dp_conn_dpy_mask + hw_sor_proto == SINGLE_TMDS_A -> 0x00730295 */
		reset_mocks();
		init_test_kms_device(&dev, 0xc57dU, 0xc57eU);
		dev.h_client = 0xc1d00001U;
		mock_or_get_info_st = fail_st;
		dev.dp_conn_dpy_mask = 0x0400U;
		dev.heads[0].hw_dpy_id = 0x0400U;
		dev.heads[0].hw_sor_proto = NVDISP_SOR_PROTO_SINGLE_TMDS_A;
		assert(kms_set_monitor_power_gsp(&dev, 0x0400U, false) == 0);
		assert(find_rm_ctrl(NV0073_CMD_DP_AUXCH_CTRL, 0U) == -1);
		assert(find_rm_ctrl(NV0073_CMD_SPECIFIC_SET_MONITOR_POWER, 0U) >= 0);

		/* 7a-v. Passive DP++ TMDS: dp_conn_dpy_mask + non_dp_or_dpy_mask -> 0x00730295 */
		reset_mocks();
		init_test_kms_device(&dev, 0xc57dU, 0xc57eU);
		dev.h_client = 0xc1d00001U;
		mock_or_get_info_st = fail_st;
		dev.dp_conn_dpy_mask = 0x0400U;
		dev.non_dp_or_dpy_mask = 0x0400U;
		assert(kms_set_monitor_power_gsp(&dev, 0x0400U, false) == 0);
		assert(find_rm_ctrl(NV0073_CMD_DP_AUXCH_CTRL, 0U) == -1);
		assert(find_rm_ctrl(NV0073_CMD_SPECIFIC_SET_MONITOR_POWER, 0U) >= 0);
	}

	/* 7b. Sibling active/armed head sharing same hw_sor OR dp_mst_dpy_mask set:
	 * power-off returns 0 without writing DPCD 0x00600 = 0x02 (D3). */
	reset_mocks();
	init_test_kms_device(&dev, 0xc57dU, 0xc57eU);
	dev.h_client = 0xc1d00001U;
	mock_or_type = 2U;
	mock_or_proto = NVDISP_SOR_PROTO_DP_B;
	mock_or_index = 1U;
	mock_dpcd_600_val = 0x01U;
	dev.heads[1].hw_active = true;
	dev.heads[1].hw_dpy_id = 0x2000U;
	dev.heads[1].hw_sor = 1U;
	assert(kms_set_monitor_power_gsp(&dev, 0x0800U, false) == 0);
	assert(mock_dpcd_600_val == 0x01U);
	assert(find_rm_ctrl(NV0073_CMD_DP_AUXCH_CTRL, 0U) == -1);

	/* 7b-ii. Sibling hw_scanout_armed head with OR_GET_INFO fallback via hs->hw_sor */
	reset_mocks();
	init_test_kms_device(&dev, 0xc57dU, 0xc57eU);
	dev.h_client = 0xc1d00001U;
	mock_or_get_info_st = 0x1fU;
	mock_dpcd_600_val = 0x01U;
	dev.heads[0].hw_dpy_id = 0x0800U;
	dev.heads[0].hw_sor = 1U;
	dev.heads[0].hw_sor_proto = NVDISP_SOR_PROTO_DP_B;
	dev.heads[1].hw_scanout_armed = true;
	dev.heads[1].hw_dpy_id = 0x2000U;
	dev.heads[1].hw_sor = 1U;
	assert(kms_set_monitor_power_gsp(&dev, 0x0800U, false) == 0);
	assert(mock_dpcd_600_val == 0x01U);
	assert(find_rm_ctrl(NV0073_CMD_DP_AUXCH_CTRL, 0U) == -1);

	/* 7b-iii. dp_mst_dpy_mask set -> skip D3 on off, allow D0 wake on on */
	reset_mocks();
	init_test_kms_device(&dev, 0xc57dU, 0xc57eU);
	dev.h_client = 0xc1d00001U;
	mock_or_type = 2U;
	mock_or_proto = NVDISP_SOR_PROTO_DP_A;
	mock_dpcd_600_val = 0x01U;
	dev.dp_mst_dpy_mask = 0x0800U;
	assert(kms_set_monitor_power_gsp(&dev, 0x0800U, false) == 0);
	assert(mock_dpcd_600_val == 0x01U);
	assert(find_rm_ctrl(NV0073_CMD_DP_AUXCH_CTRL, 0U) == -1);
	mock_dpcd_600_val = 0x02U;
	assert(kms_set_monitor_power_gsp(&dev, 0x0800U, true) == 0);
	assert(mock_dpcd_600_val == 0x01U);

	/* 7c. Hot-unplugged DP sink on on == false: 0x00600 & 0x00000 AUX fail +
	 * GET_CONNECT_STATE (0x00730108) returns st == 0 && (display_mask & dpy_id) == 0
	 * -> returns 0 and updates dsc_disconnected_mask, while connected dead-AUX -> -EIO. */
	reset_mocks();
	init_test_kms_device(&dev, 0xc57dU, 0xc57eU);
	dev.h_client = 0xc1d00001U;
	mock_or_type = 2U;
	mock_or_proto = NVDISP_SOR_PROTO_DP_A;
	mock_dp_aux_600_fail = true;
	mock_dp_aux_00_fail = true;
	mock_conn_state_mask = 0x0800U; /* Still connected -> -EIO */
	assert(kms_set_monitor_power_gsp(&dev, 0x0800U, false) == -EIO);
	assert((dev.dsc_disconnected_mask & 0x0800U) == 0U);

	mock_conn_state_mask = 0U; /* Hot-unplugged */
	dev.dsc_teardown_sink_mask = 0x0800U;
	dev.dsc_teardown_fec_ready_mask = 0x0800U;
	dev.dsc_pending_power_off_mask = 0x0800U;
	assert(kms_set_monitor_power_gsp(&dev, 0x0800U, false) == 0);
	assert(find_rm_ctrl(NV0073_CMD_SYSTEM_GET_CONNECT_STATE, 0U) >= 0);
	assert((dev.dsc_disconnected_mask & 0x0800U) == 0x0800U);
	assert((dev.dsc_teardown_sink_mask & 0x0800U) == 0U);
	assert((dev.dsc_teardown_fec_ready_mask & 0x0800U) == 0U);
	assert((dev.dsc_pending_power_off_mask & 0x0800U) == 0U);
}

/* ---- Test 8: M1 F3 kms_hw_detach_head_core() unblankable scanout refusal ---- */
static void test_f3_detach_head_unblankable_win(void)
{
	struct nv_rs_kms_device dev;

	/* 8a. C57D: has_scanout && !win_ready[0] with active BAR0 win_armed refuses detach. */
	reset_mocks();
	init_test_kms_device(&dev, 0xc57dU, 0xc57eU);
	dev.hw_channels_ready = true;
	dev.core_pb.cpu_va = mock_core_pb_ring;
	dev.core_pb.size = NVDISP_PB_RING_BYTES;
	dev.win_ready[0] = false;
	dev.heads[0].hw_scanout_armed = true;
	mock_bar0[(NVDISP_WIN_ARMED_BAR0_BASE + NVDISP_WIN_SET_CTX_DMA_ISO0) >> 2] = 0xfeed0001U;
	assert(!kms_hw_detach_head_core(&dev, 0U));
	assert(find_pb_write(0xffU, NVDISP_CORE_UPDATE, 0U) == -1);
	for (u32 i = 0U; i < ev_log_n; i++)
		assert(ev_log[i].kind != EV_CORE_KICKOFF);

	/* 8b. C57D: has_scanout && win_ready[0] && win_pb[0].cpu_va == NULL with OFFSET_ISO0 != 0 */
	reset_mocks();
	init_test_kms_device(&dev, 0xc57dU, 0xc57eU);
	dev.hw_channels_ready = true;
	dev.core_pb.cpu_va = mock_core_pb_ring;
	dev.core_pb.size = NVDISP_PB_RING_BYTES;
	dev.win_ready[0] = true;
	dev.win_pb[0].cpu_va = NULL;
	dev.heads[0].hw_active = true;
	mock_bar0[(NVDISP_WIN_ARMED_BAR0_BASE + NVDISP_WIN_SET_OFFSET_ISO0) >> 2] = 0x00010000U;
	assert(!kms_hw_detach_head_core(&dev, 0U));
	assert(find_pb_write(0xffU, NVDISP_CORE_UPDATE, 0U) == -1);

	/* 8c. C97D: has_scanout && !win_ready[0] with SURF_LO_ISO0 != 0 refuses detach. */
	reset_mocks();
	mock_core_is_c9 = true;
	init_test_kms_device(&dev, 0xc97dU, 0xc97eU);
	dev.hw_channels_ready = true;
	dev.core_pb.cpu_va = mock_core_pb_ring;
	dev.core_pb.size = NVDISP_PB_RING_BYTES;
	dev.win_ready[0] = false;
	dev.heads[0].hw_active = true;
	mock_bar0[(NVDISP_WIN_ARMED_BAR0_BASE + NVDISP_WIN_SET_SURF_LO_ISO0) >> 2] = 0x10000001U;
	assert(!kms_hw_detach_head_core(&dev, 0U));
	assert(find_pb_write(0xffU, NVDISP_CORE_UPDATE, 0U) == -1);

	/* 8d. C57D: has_scanout && !win_ready[0] with BAR0 win_armed == 0 detaches cleanly. */
	reset_mocks();
	init_test_kms_device(&dev, 0xc57dU, 0xc57eU);
	dev.hw_channels_ready = true;
	dev.core_pb.cpu_va = mock_core_pb_ring;
	dev.core_pb.size = NVDISP_PB_RING_BYTES;
	dev.win_ready[0] = false;
	dev.heads[0].hw_active = true;
	assert(kms_hw_detach_head_core(&dev, 0U));
	assert(find_pb_write(0xffU, NVDISP_CORE_UPDATE, 0U) >= 0);
}

/* ---- Test 9: M1 F4 kms_quiesce_boot_firmware_scanout() w>=4 OWNER_NONE handling ---- */
static void test_f4_quiesce_owner_none_high_wins(void)
{
	struct nv_rs_kms_device dev;

	/* 9a. w=5 (>= n_heads=4) with ARMED ISO0 != 0 and WIN_SET_CTRL == 0xf (OWNER_NONE),
	 * active_sors == 0 && active_heads == 0, WIN[1] needing owner normalization (0 -> 1):
	 * Step 3 still executes cleanly and normalizes WIN_SET_CTRL. */
	reset_mocks();
	init_test_kms_device(&dev, 0xc57dU, 0xc57eU);
	dev.hw_channels_ready = true;
	dev.core_pb.cpu_va = mock_core_pb_ring;
	dev.core_pb.size = NVDISP_PB_RING_BYTES;
	for (u32 w = 0U; w < 8U; w++)
		mock_bar0[(NVDISP_CORE_WIN_SET_CTRL_BASE + w * 0x80U) >> 2] =
			(w < 4U) ? w : 0xfU;
	mock_bar0[(NVDISP_CORE_WIN_SET_CTRL_BASE + 1U * 0x80U) >> 2] = 0U; /* Needs norm 0 -> 1 */
	mock_bar0[(NVDISP_WIN_ARMED_BAR0_BASE + 5U * NV_UDISP_CHANNEL_STRIDE +
		   NVDISP_WIN_SET_CTX_DMA_ISO0) >> 2] = 0xfeed0005U;

	kms_quiesce_boot_firmware_scanout(&dev, 4U);
	{
		int iwin1 = find_pb_write(0xffU, NVDISP_CORE_WIN_SET_CTRL_BASE + 1U * 0x80U, 0U);
		int iwin5 = find_pb_write(0xffU, NVDISP_CORE_WIN_SET_CTRL_BASE + 5U * 0x80U, 0U);
		int icore = find_pb_write(0xffU, NVDISP_CORE_UPDATE, 0U);
		assert(iwin1 >= 0 && pb_writes[iwin1].data == 1U);
		assert(iwin5 >= 0 && pb_writes[iwin5].data == 0xfU);
		assert(icore > iwin5);
	}

	/* 9b. Head 0 / SOR[1] / WIN[0] active & blankable while w=6 has ARMED ISO0 != 0
	 * and WIN_SET_CTRL == 0xf: w=6 does NOT block head 0 detach and Step 3 runs. */
	reset_mocks();
	init_test_kms_device(&dev, 0xc57dU, 0xc57eU);
	dev.hw_channels_ready = true;
	dev.core_pb.cpu_va = mock_core_pb_ring;
	dev.core_pb.size = NVDISP_PB_RING_BYTES;
	dev.win_ready[0] = true;
	dev.win_pb[0].cpu_va = mock_win_pb_ring[0];
	dev.win_pb[0].size = NVDISP_PB_RING_BYTES;
	mock_bar0[(NVDISP_CORE_SOR_SET_CTRL_BASE + 1U * 0x20U) >> 2] = 0x00000901U;
	mock_bar0[(NVDISP_CORE_HEAD_BASE + 0U * 0x400U + NVDISP_HEAD_SET_DISPLAY_ID0) >> 2] = 0x2000U;
	for (u32 w = 0U; w < 8U; w++)
		mock_bar0[(NVDISP_CORE_WIN_SET_CTRL_BASE + w * 0x80U) >> 2] =
			(w < 4U) ? w : 0xfU;
	mock_bar0[(NVDISP_CORE_WIN_SET_CTRL_BASE + 1U * 0x80U) >> 2] = 0U;
	mock_bar0[(NVDISP_WIN_ARMED_BAR0_BASE + 0U * NV_UDISP_CHANNEL_STRIDE +
		   NVDISP_WIN_SET_CTX_DMA_ISO0) >> 2] = 0xfeed0001U;
	mock_bar0[(NVDISP_WIN_ARMED_BAR0_BASE + 6U * NV_UDISP_CHANNEL_STRIDE +
		   NVDISP_WIN_SET_CTX_DMA_ISO0) >> 2] = 0xfeed0006U;

	kms_quiesce_boot_firmware_scanout(&dev, 4U);
	{
		int iwin_upd = find_pb_write(0U, NVDISP_WIN_UPDATE, 0U);
		int i_detach_upd = find_pb_write(0xffU, NVDISP_CORE_UPDATE, 0U);
		int isor = find_pb_write(0xffU, NVDISP_CORE_SOR_SET_CTRL_BASE + 1U * 0x20U, 0U);
		int idpy = find_pb_write(0xffU, NVDISP_CORE_HEAD_BASE + NVDISP_HEAD_SET_DISPLAY_ID0, 0U);
		int iwin1_norm = find_pb_write(0xffU, NVDISP_CORE_WIN_SET_CTRL_BASE + 1U * 0x80U,
					       (u32)i_detach_upd + 1U);
		int i_norm_upd = find_pb_write(0xffU, NVDISP_CORE_UPDATE, (u32)i_detach_upd + 1U);
		assert(iwin_upd >= 0 && i_detach_upd > iwin_upd);
		assert(isor >= 0 && pb_writes[isor].data == 0U && isor < i_detach_upd);
		assert(idpy >= 0 && pb_writes[idpy].data == 0U && idpy < i_detach_upd);
		assert(iwin1_norm >= 0 && pb_writes[iwin1_norm].data == 1U);
		assert(i_norm_upd > iwin1_norm);
	}
}

int main(void)
{
	test_c57d_init_and_gop_quiesce();
	test_dp_train_and_core_wait();
	test_c57d_crc32_inactive_head();
	test_drm_atomic_flush_failed_commit();
	test_teardown_order();
	test_cross_gen_prealloc_init();
	test_f1_monitor_power_edge_cases();
	test_f3_detach_head_unblankable_win();
	test_f4_quiesce_owner_none_high_wins();
	puts("nvdisp_c57d_test: all assertions passed");
	return 0;
}
