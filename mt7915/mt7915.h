/* SPDX-License-Identifier: BSD-3-Clause-Clear */
/* Copyright (C) 2020 MediaTek Inc. */

#ifndef __MT7915_H
#define __MT7915_H

#include <linux/interrupt.h>
#include <linux/ktime.h>
#include "../mt76_connac.h"
#include "regs.h"

#define MT7915_MAX_INTERFACES		19
#define MT7915_MAX_BSS			16
#define MT7915_WTBL_BMC_SIZE		32
#define MT7915_WTBL_SIZE		288
#define MT7916_WTBL_SIZE		544
#define MT7915_WTBL_RESERVED		(mt7915_wtbl_size(dev) - 1)
#define MT7915_WTBL_STA_SIZE		(mt7915_wtbl_size(dev) - \
					 MT7915_WTBL_BMC_SIZE)

#define MT7915_WATCHDOG_TIME		(HZ / 10)
#define MT7915_RESET_TIMEOUT		(30 * HZ)

#define MT7915_TX_RING_SIZE		2048
#define MT7915_TX_MCU_RING_SIZE		256
#define MT7915_TX_FWDL_RING_SIZE	128

#define MT7915_RX_RING_SIZE		1536
#define MT7915_RX_MCU_RING_SIZE		512

#define MT7915_FIRMWARE_WA		"mediatek/mt7915_wa.bin"
#define MT7915_FIRMWARE_WM		"mediatek/mt7915_wm.bin"
#define MT7915_ROM_PATCH		"mediatek/mt7915_rom_patch.bin"

#define MT7916_FIRMWARE_WA		"mediatek/mt7916_wa.bin"
#define MT7916_FIRMWARE_WM		"mediatek/mt7916_wm.bin"
#define MT7916_ROM_PATCH		"mediatek/mt7916_rom_patch.bin"

#define MT7981_FIRMWARE_WA		"mediatek/mt7981_wa.bin"
#define MT7981_FIRMWARE_WM		"mediatek/mt7981_wm.bin"
#define MT7981_ROM_PATCH		"mediatek/mt7981_rom_patch.bin"

#define MT7986_FIRMWARE_WA		"mediatek/mt7986_wa.bin"
#define MT7986_FIRMWARE_WM		"mediatek/mt7986_wm.bin"
#define MT7986_FIRMWARE_WM_MT7975	"mediatek/mt7986_wm_mt7975.bin"
#define MT7986_ROM_PATCH		"mediatek/mt7986_rom_patch.bin"
#define MT7986_ROM_PATCH_MT7975		"mediatek/mt7986_rom_patch_mt7975.bin"

#define MT7915_EEPROM_DEFAULT		"mediatek/mt7915_eeprom.bin"
#define MT7915_EEPROM_DEFAULT_DBDC	"mediatek/mt7915_eeprom_dbdc.bin"
#define MT7916_EEPROM_DEFAULT		"mediatek/mt7916_eeprom.bin"

#define MT7981_EEPROM_MT7976_DEFAULT_DBDC	"mediatek/mt7981_eeprom_mt7976_dbdc.bin"
#define MT7981_EEPROM_MT7976_DEFAULT_DBDC_INT	"mediatek/mt7981_eeprom_mt7976_dbdc_2i5i.bin"

#define MT7986_EEPROM_MT7975_DEFAULT		"mediatek/mt7986_eeprom_mt7975.bin"
#define MT7986_EEPROM_MT7975_DUAL_DEFAULT	"mediatek/mt7986_eeprom_mt7975_dual.bin"
#define MT7986_EEPROM_MT7976_DEFAULT		"mediatek/mt7986_eeprom_mt7976.bin"
#define MT7986_EEPROM_MT7976_DEFAULT_DBDC	"mediatek/mt7986_eeprom_mt7976_dbdc.bin"
#define MT7986_EEPROM_MT7976_DUAL_DEFAULT	"mediatek/mt7986_eeprom_mt7976_dual.bin"

#define MT7915_EEPROM_SIZE		3584
#define MT7916_EEPROM_SIZE		4096

#define MT7915_EEPROM_BLOCK_SIZE	16
#define MT7915_WED_TOKEN_SIZE		8192
#define MT7915_WED_TOKEN_SIZE_V0	7168
#define MT7915_WED_SW_TOKEN_SIZE	1024
#define MT7915_TOKEN_SIZE		8192

#define MT7915_CFEND_RATE_DEFAULT	0x49	/* OFDM 24M */
#define MT7915_CFEND_RATE_11B		0x03	/* 11B LP, 11M */

#define MT7915_THERMAL_THROTTLE_MAX	100
#define MT7915_CDEV_THROTTLE_MAX	99

#define MT7915_SKU_RATE_NUM		161
#define MT7915_SKU_PATH_NUM		185

#define MT7915_MAX_TWT_AGRT		16
#define MT7915_MAX_STA_TWT_AGRT		8
#define MT7915_MIN_TWT_DUR 64
#define MT7915_MAX_QUEUE		(MT_RXQ_BAND2 + __MT_MCUQ_MAX + 2)

#define MT7915_WED_RX_TOKEN_SIZE	12288

#define MT7915_CRIT_TEMP_IDX		0
#define MT7915_MAX_TEMP_IDX		1
#define MT7915_CRIT_TEMP		110
#define MT7915_MAX_TEMP			120

#define MT7915_RTS_LEN_THRES		0x92b
#define IP_DSCP_NUM			64

#define MT7915_BUILD_TIME_LEN		24

#define AMPDU_ADDBA_SUCC_SHFT IEEE80211_NUM_TIDS

struct mt7915_vif;
struct mt7915_sta;
struct mt7915_dfs_pulse;
struct mt7915_dfs_pattern;

enum mt7915_ram_type {
	MT7915_RAM_TYPE_WM,
	MT7915_RAM_TYPE_WA,
	__MT7915_RAM_TYPE_MAX,
};

enum mt7915_coredump_state {
	MT7915_COREDUMP_IDLE = 0,
	MT7915_COREDUMP_MANUAL_WA,
	MT7915_COREDUMP_MANUAL_WM,
	MT7915_COREDUMP_AUTO,
};

enum mt7915_txq_id {
	MT7915_TXQ_FWDL = 16,
	MT7915_TXQ_MCU_WM,
	MT7915_TXQ_BAND0,
	MT7915_TXQ_BAND1,
	MT7915_TXQ_MCU_WA,
};

enum mt7915_rxq_id {
	MT7915_RXQ_BAND0 = 0,
	MT7915_RXQ_BAND1,
	MT7915_RXQ_MCU_WM = 0,
	MT7915_RXQ_MCU_WA,
	MT7915_RXQ_MCU_WA_EXT,
};

enum mt7916_rxq_id {
	MT7916_RXQ_MCU_WM = 0,
	MT7916_RXQ_MCU_WA,
	MT7916_RXQ_MCU_WA_MAIN,
	MT7916_RXQ_MCU_WA_EXT,
	MT7916_RXQ_BAND0,
	MT7916_RXQ_BAND1,
};

struct mt7915_twt_flow {
	struct list_head list;
	u64 start_tsf;
	u64 tsf;
	u32 duration;
	u16 wcid;
	__le16 mantissa;
	u8 exp;
	u8 table_id;
	u8 id;
	u8 protection:1;
	u8 flowtype:1;
	u8 trigger:1;
	u8 sched:1;
};

DECLARE_EWMA(avg_signal, 10, 8)

#define VOW_MAX_STA_DWRR_NUM    8
#define VOW_WATF_LEVEL_NUM      4
#define VOW_FEATURE_BWCG        BIT(3)
#define UMAC_BWC_GROUP_MIN      40


enum ext_cmd_vow_drr_ctrl {
	/* Type 1 */
	VOW_DRR_STA_ALL             	= 0x00,
	VOW_DRR_STA_BSS_GROUP           = 0x01,
	VOW_DRR_STA_AC0_QUA_ID      	= 0x03,
	VOW_DRR_STA_AC1_QUA_ID      	= 0x04,
	VOW_DRR_STA_AC2_QUA_ID      	= 0x05,
	VOW_DRR_STA_AC3_QUA_ID      	= 0x06,

	/* Type 2 */
	VOW_DRR_AIRTIME_DEFICIT_BOUND   = 0x10,

	/* Type 3 */
	VOW_DRR_AIRTIME_QUANTUM_L0  	= 0x20,
	VOW_DRR_AIRTIME_QUANTUM_L1  	= 0x21,
	VOW_DRR_AIRTIME_QUANTUM_L2  	= 0x22,
	VOW_DRR_AIRTIME_QUANTUM_L3  	= 0x23,
	VOW_DRR_AIRTIME_QUANTUM_L4  	= 0x24,
	VOW_DRR_AIRTIME_QUANTUM_L5  	= 0x25,
	VOW_DRR_AIRTIME_QUANTUM_L6  	= 0x26,
	VOW_DRR_AIRTIME_QUANTUM_L7  	= 0x27,
	VOW_DRR_AIRTIME_QUANTUM_ALL 	= 0x28,
	VOW_DRR_STA_PAUSE_SETTING       = 0x30,
};

enum {
	LOW_POWER_TX_TPO_POWER_BOOST = 1,		/* PB-TPO */
	LOW_POWER_TX_TPO_POWER_REDUCE,			/* LP-TPO */
	LOW_POWER_TX_TPO_ANTENNA_REDUCE,		/* Min Tx TPO */
};

struct mt7915_vow_sta_cfg{
	u8 bss_grp_idx;
	u8 dwrr_quantum[IEEE80211_NUM_ACS];
	bool paused;
};

struct mt7915_vow_cfg{
	/*ATF setting */
	u32  vow_feature;
	bool vow_atf_en;
	u8   refill_period;
	u8   sta_max_wait_time;
	u8   vow_sta_dwrr_quantum[VOW_MAX_STA_DWRR_NUM];
	u8   vow_show_en;
	u32  vow_show_sta;

	/*WATF setting */
	bool	vow_watf_en;
};


struct mt7915_sta {
	struct mt76_wcid wcid; /* must be first */

	struct mt7915_vif *vif;

	struct list_head rc_list;
	struct list_head stats_list;
	u32 airtime_ac[8];

	int ack_signal;
	struct ewma_avg_signal avg_ack_signal;

	unsigned long changed;
	unsigned long jiffies;
	struct mt76_connac_sta_key_conf bip;

	struct {
		u8 flowid_mask;
		struct mt7915_twt_flow flow[MT7915_MAX_STA_TWT_AGRT];
	} twt;
	struct mt7915_vow_sta_cfg vow_sta_cfg;
};

struct mt7915_vif_cap {
	bool ht_ldpc:1;
	bool vht_ldpc:1;
	bool he_ldpc:1;
	bool vht_su_ebfer:1;
	bool vht_su_ebfee:1;
	bool vht_mu_ebfer:1;
	bool vht_mu_ebfee:1;
	bool he_su_ebfer:1;
	bool he_su_ebfee:1;
	bool he_mu_ebfer:1;
};

struct mt7915_vif {
	struct mt76_vif_link mt76; /* must be first */

	struct mt7915_vif_cap cap;
	struct mt7915_sta sta;
	struct mt7915_phy *phy;

	struct ieee80211_tx_queue_params queue_params[IEEE80211_NUM_ACS];
	struct cfg80211_bitrate_mask bitrate_mask;
	/* QoS map support */
	u8 qos_map[IP_DSCP_NUM];
};

/* crash-dump */
struct mt7915_crash_data {
	guid_t guid;
	struct timespec64 timestamp;

	u8 *memdump_buf;
	size_t memdump_buf_len;
};

struct mt7915_hif {
	struct list_head list;

	struct device *dev;
	void __iomem *regs;
	int irq;
	u32 index;
};

#ifdef CONFIG_MTK_VENDOR
enum csi_bw {
	CSI_BW20,
	CSI_BW40,
	CSI_BW80,
	CSI_BW160
};

#define CSI_BW20_DATA_COUNT	64
#define CSI_BW40_DATA_COUNT	128
#define CSI_BW80_DATA_COUNT	256
#define CSI_BW160_DATA_COUNT	512

struct csi_data {
	u8 ch_bw;
	u16 data_num;
	s16 data_i[CSI_BW160_DATA_COUNT];
	s16 data_q[CSI_BW160_DATA_COUNT];
	u8 band;
	s8 rssi;
	u8 snr;
	u32 ts;
	u8 data_bw;
	u8 pri_ch_idx;
	u8 ta[ETH_ALEN];
	u32 ext_info;
	u8 rx_mode;
	u32 chain_info;
	u16 tx_idx;
	u16 rx_idx;
	u32 segment_num;
	u8 remain_last;
	u16 pkt_sn;
	u8 tr_stream;

	struct list_head node;
};

struct csi_mac_filter {
	struct list_head node;

	u8 mac[ETH_ALEN];
	u32 interval;
};

#define DEL_CSI_MAC 0
#define ADD_CSI_MAC 1
#define SHOW_CSI_MAC 2

#define MAX_CSI_MAC_NUM 10

#define MT7915_AIR_MONITOR_MAX_ENTRY	16
#define MT7915_AIR_MONITOR_MAX_GROUP	MT7915_AIR_MONITOR_MAX_ENTRY >> 1

struct mt7915_air_monitor_group {
	bool enable;
	bool used[2];
};

struct mt7915_air_monitor_entry {
	bool enable;

	u8 group_idx;
	u8 group_used_idx;
	u8 muar_idx;
	u8 addr[ETH_ALEN];
	unsigned int last_seen;
	s8 rssi[4];
	struct ieee80211_sta *sta;
};

struct mt7915_air_monitor_ctrl {
	u8 enable;

	struct mt7915_air_monitor_group group[MT7915_AIR_MONITOR_MAX_GROUP];
	struct mt7915_air_monitor_entry entry[MT7915_AIR_MONITOR_MAX_ENTRY];
};
#endif

struct mt7915_scs_ctrl {
	u64 tx_bytes_last_sec;
	u64 rx_bytes_last_sec;
	bool scs_enable;
	s8 sta_min_rssi;
	u16 tput;
	u8 active_sta;
};

struct mt7915_phy {
	struct mt76_phy *mt76;
	struct mt7915_dev *dev;

	struct ieee80211_sband_iftype_data iftype[NUM_NL80211_BANDS][NUM_NL80211_IFTYPES];

	struct ieee80211_vif *monitor_vif;

	struct thermal_cooling_device *cdev;
	u8 cdev_state;
	u8 throttle_state;
	u32 throttle_temp[2]; /* 0: critical high, 1: maximum */

	u32 rxfilter;
	u64 omac_mask;

	u16 noise;

	s16 coverage_class;
	u8 slottime;

	u32 trb_ts;

	u32 rx_ampdu_ts;
	u32 ampdu_ref;

	u8 muru_onoff;

	struct mt76_mib_stats mib;
	struct mt76_channel_state state_ts;
	struct delayed_work ipi_work;

	bool sku_limit_en:1;
	bool sku_path_en:1;

	u8 stats_work_count;
	struct list_head stats_list;
	spinlock_t stats_lock;

	bool rdd_tx_paused;

#ifdef CONFIG_NL80211_TESTMODE
	u32 *reg_backup;
#endif

#ifdef CONFIG_MTK_VENDOR
	struct {
		struct list_head data_list;
		spinlock_t data_lock;
		u32 count;
		bool mask;
		bool reorder;
		bool enable;

		struct mutex mac_filter_lock;
		struct list_head mac_filter_list;
		u8 mac_filter_cnt;

		struct csi_data buffered_csi;
		u32 interval;
		u32 last_record;
	} csi;

	struct mt7915_air_monitor_ctrl amnt_ctrl;

	u8 dfs_tx_mode;
#endif
	struct mt7915_scs_ctrl scs_ctrl;
#ifdef CONFIG_MTK_DEBUG
	bool sr_enable;
#endif
};

#ifdef CONFIG_MTK_DEBUG
enum {
	ADIE0,
	ADIE1,
	ADIE_MAX_CNT,
};
#endif

struct mt7915_dev {
	union { /* must be first */
		struct mt76_dev mt76;
		struct mt76_phy mphy;
	};

	struct mt7915_hif *hif2;
	struct mt7915_reg_desc reg;
	u8 q_id[MT7915_MAX_QUEUE];
	u32 q_int_mask[MT7915_MAX_QUEUE];
	u32 wfdma_mask;

	const struct mt76_bus_ops *bus_ops;
	struct mt7915_phy phy;

	/* monitor rx chain configured channel */
	struct cfg80211_chan_def rdd2_chandef;
	struct mt7915_phy *rdd2_phy;

	u16 chainmask;
	u16 chainshift;
	u32 hif_idx;

	struct work_struct init_work;
	struct work_struct rc_work;
	struct work_struct dump_work;
	struct work_struct reset_work;
	wait_queue_head_t reset_wait;

	struct {
		u32 state;
		u32 wa_reset_count;
		u32 wm_reset_count;
		bool hw_full_reset:1;
		bool hw_init_done:1;
		bool restart:1;
	} recovery;

	/* protects coredump data */
	struct mutex dump_mutex;
	u8 dump_state;
#ifdef CONFIG_DEV_COREDUMP
	struct {
		struct mt7915_crash_data *crash_data[__MT7915_RAM_TYPE_MAX];
	} coredump;
#endif

	struct list_head sta_rc_list;
	struct list_head twt_list;
	spinlock_t reg_lock;

	u32 hw_pattern;

	bool limited_wtbl_size;
	bool dbdc_support;
	u8 eeprom_mode;
	bool muru_debug;
	bool ibf;
	bool full_reset_disable;

	u8 monitor_mask;

	bool rdd_emulate;
	bool rdd_log_en;

	struct dentry *debugfs_dir;
	struct rchan *relay_fwlog;

	struct {
		const u32 *rev;
		u32 group_size;
		u32 dpd_size;
		u8 ch_num_2g_bw20;
		u8 ch_num_5g_bw20;
		u8 ch_num_5g_bw160;
		u8 ch_num_6g_bw20;
		u8 ch_num_6g_bw160;
		u32 cur_offs;
	} precal;

	struct {
		u8 debug_wm;
		u8 debug_wa;
		u8 debug_bin;
	} fw;

	struct {
		u16 table_mask;
		u8 n_agrt;
	} twt;

	struct reset_control *rstc;
	void __iomem *dcm;
	void __iomem *sku;

#ifdef CONFIG_MTK_DEBUG
	u16 wlan_idx;
	struct {
		u32 fixed_rate;
		u32 l1debugfs_reg;
		u32 l2debugfs_reg;
		u32 mac_reg;
		u32 fw_dbg_module;
		u8 fw_dbg_lv;
		u32 bcn_total_cnt[2];
		u16 fwlog_seq;
		bool dump_mcu_pkt;
		bool dump_txd;
		bool dump_tx_pkt;
		bool dump_rx_pkt;
		bool dump_rx_raw;
		u32 token_idx;

		struct {
			u8 tpo;
			u8 pb_tpo;
			u8 lp_tpo;
			u8 min_tx_tpo;
		} lp;
	} dbg;
	const struct mt7915_dbg_reg_desc *dbg_reg;

	struct {
		u16 id;
		u16 version;
	} adie[ADIE_MAX_CNT];
	bool disable_dynamic_txop;
#endif

	struct delayed_work scs_work;
	struct delayed_work vow_work;
	struct mt7915_vow_cfg vow_cfg;

	bool wmm_pbc_enable;
	struct work_struct wmm_pbc_work;
	u32 adie_type;
};

enum {
	WFDMA0 = 0x0,
	WFDMA1,
	WFDMA_EXT,
	__MT_WFDMA_MAX,
};

enum rdd_idx {
	MT_RDD_IDX_BAND0,	/* RDD idx for band idx 0 (single-band) */
	MT_RDD_IDX_BAND1,	/* RDD idx for band idx 1 */
	MT_RDD_IDX_BACKGROUND,	/* RDD idx for background chain */
};

enum mt7915_rdd_cmd {
	RDD_STOP,
	RDD_START,
	RDD_DET_MODE,
	RDD_RADAR_EMULATE,
	RDD_START_TXQ = 20,
	RDD_SET_WF_ANT = 30,
	RDD_CAC_START = 50,
	RDD_CAC_END,
	RDD_NORMAL_START,
	RDD_DISABLE_DFS_CAL,
	RDD_PULSE_DBG,
	RDD_READ_PULSE,
	RDD_RESUME_BF,
	RDD_IRQ_OFF,
};

static inline int
mt7915_get_rdd_idx(struct mt7915_phy *phy, bool is_background)
{
	if (!phy->mt76->cap.has_5ghz)
		return -1;

	if (is_background)
		return MT_RDD_IDX_BACKGROUND;

	return phy->mt76->band_idx;
}

static inline bool
mt7915_is_atf_default_on(struct wiphy *wiphy, struct mt7915_dev *dev)
{
	return !wiphy_ext_feature_isset(wiphy, NL80211_EXT_FEATURE_AIRTIME_FAIRNESS) ||
	       mtk_wed_device_active(&dev->mt76.mmio.wed);
}

static inline struct mt7915_phy *
mt7915_hw_phy(struct ieee80211_hw *hw)
{
	struct mt76_phy *phy = hw->priv;

	return phy->priv;
}

static inline struct mt7915_dev *
mt7915_hw_dev(struct ieee80211_hw *hw)
{
	struct mt76_phy *phy = hw->priv;

	return container_of(phy->dev, struct mt7915_dev, mt76);
}

static inline struct mt7915_phy *
mt7915_ext_phy(struct mt7915_dev *dev)
{
	struct mt76_phy *phy = dev->mt76.phys[MT_BAND1];

	if (!phy)
		return NULL;

	return phy->priv;
}

/* without dbdc, the chainmask is stored unshifted, even if the phy is
 * bound to band 1
 */
static inline u8 mt7915_band_chainshift(struct mt7915_phy *phy)
{
	struct mt7915_dev *dev = phy->dev;

	if (!dev->dbdc_support)
		return 0;

	return phy->mt76->band_idx * dev->chainshift;
}

static inline u16 mt7915_band_chainmask(struct mt7915_phy *phy)
{
	return phy->mt76->chainmask >> mt7915_band_chainshift(phy);
}

static inline u32 mt7915_check_adie(struct mt7915_dev *dev, bool sku)
{
	u32 mask = sku ? MT_CONNINFRA_SKU_MASK : MT_ADIE_TYPE_MASK;
	if (!is_mt798x(&dev->mt76))
		return 0;

	return mt76_rr(dev, MT_CONNINFRA_SKU_DEC_ADDR) & mask;
}

extern const struct ieee80211_ops mt7915_ops;
extern const struct mt76_testmode_ops mt7915_testmode_ops;
extern struct pci_driver mt7915_pci_driver;
extern struct pci_driver mt7915_hif_driver;
extern struct platform_driver mt798x_wmac_driver;

#ifdef CONFIG_MT798X_WMAC
int mt7986_wmac_enable(struct mt7915_dev *dev);
void mt7986_wmac_disable(struct mt7915_dev *dev);
#else
static inline int mt7986_wmac_enable(struct mt7915_dev *dev)
{
	return 0;
}

static inline void mt7986_wmac_disable(struct mt7915_dev *dev)
{
}
#endif
struct mt7915_dev *mt7915_mmio_probe(struct device *pdev,
				     void __iomem *mem_base, u32 device_id);
void mt7915_wfsys_reset(struct mt7915_dev *dev);
irqreturn_t mt7915_irq_handler(int irq, void *dev_instance);
u64 __mt7915_get_tsf(struct ieee80211_hw *hw, struct mt7915_vif *mvif);
u32 mt7915_wed_init_buf(void *ptr, dma_addr_t phys, int token_id);

int mt7915_register_device(struct mt7915_dev *dev);
void mt7915_unregister_device(struct mt7915_dev *dev);
int mt7915_eeprom_precal_init(struct mt7915_dev *dev);
int mt7915_eeprom_init(struct mt7915_dev *dev);
void mt7915_eeprom_parse_hw_cap(struct mt7915_dev *dev,
				struct mt7915_phy *phy);
int mt7915_eeprom_get_target_power(struct mt7915_dev *dev,
				   struct ieee80211_channel *chan,
				   u8 chain_idx);
s8 mt7915_eeprom_get_power_delta(struct mt7915_dev *dev, int band);
bool mt7915_eeprom_has_background_radar(struct mt7915_dev *dev);
int mt7915_dma_init(struct mt7915_dev *dev, struct mt7915_phy *phy2);
void mt7915_dma_prefetch(struct mt7915_dev *dev);
void mt7915_dma_cleanup(struct mt7915_dev *dev);
int mt7915_dma_reset(struct mt7915_dev *dev, bool force);
int mt7915_dma_start(struct mt7915_dev *dev, bool reset, bool wed_reset);
int mt7915_txbf_init(struct mt7915_dev *dev);
void mt7915_init_txpower(struct mt7915_phy *phy);
int mt7915_init_vif(struct mt7915_phy *phy, struct ieee80211_vif *vif, bool bf_en);
void mt7915_deinit_vif(struct mt7915_phy *phy, struct ieee80211_vif *vif);
void mt7915_reset(struct mt7915_dev *dev);
void mt7915_coredump(struct mt7915_dev *dev, u8 state);
int mt7915_run(struct ieee80211_hw *hw);
int mt7915_mcu_init(struct mt7915_dev *dev);
int mt7915_mcu_init_firmware(struct mt7915_dev *dev);
int mt7915_mcu_twt_agrt_update(struct mt7915_dev *dev,
			       struct mt7915_vif *mvif,
			       struct mt7915_twt_flow *flow,
			       int cmd);
int mt7915_mcu_add_dev_info(struct mt7915_phy *phy,
			    struct ieee80211_vif *vif, bool enable);
int mt7915_mcu_add_bss_info(struct mt7915_phy *phy,
			    struct ieee80211_vif *vif, int enable);
int mt7915_mcu_update_bss_rfch(struct mt7915_phy *phy,
			       struct ieee80211_vif *vif);
int __mt7915_mcu_add_sta(struct mt7915_dev *dev, struct ieee80211_vif *vif,
			 struct ieee80211_sta *sta, struct mt76_wcid *wcid,
			 int conn_state, bool newly);
static inline int
mt7915_mcu_add_sta(struct mt7915_dev *dev, struct ieee80211_vif *vif,
		   struct ieee80211_sta *sta, int conn_state, bool newly)
{
	return __mt7915_mcu_add_sta(dev, vif, sta, NULL, conn_state, newly);
}
void mt7915_mcu_update_sta_rec_bw(void *data, struct ieee80211_sta *sta);

int mt7915_mcu_add_tx_ba(struct mt7915_dev *dev,
			 struct ieee80211_ampdu_params *params,
			 bool add);
int mt7915_mcu_add_rx_ba(struct mt7915_dev *dev,
			 struct ieee80211_ampdu_params *params,
			 bool add);
int mt7915_mcu_update_bss_color(struct mt7915_dev *dev, struct ieee80211_vif *vif,
				struct cfg80211_he_bss_color *he_bss_color);
int mt7915_mcu_add_inband_discov(struct mt7915_dev *dev, struct ieee80211_vif *vif,
				 u32 changed);
int mt7915_mcu_add_beacon(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
			  int enable);
int mt7915_mcu_set_protection(struct mt7915_phy *phy, struct ieee80211_vif *vif,
			      u8 ht_mode, bool use_cts_prot);
int mt7915_mcu_add_obss_spr(struct mt7915_phy *phy, struct ieee80211_vif *vif,
			    struct ieee80211_he_obss_pd *he_obss_pd);
int mt7915_mcu_add_rate_ctrl(struct mt7915_dev *dev, struct ieee80211_vif *vif,
			     struct ieee80211_sta *sta, struct mt76_wcid *wcid,
			     bool changed);
int mt7915_mcu_add_smps(struct mt7915_dev *dev, struct ieee80211_vif *vif,
			struct ieee80211_sta *sta);
int mt7915_set_channel(struct mt76_phy *mphy);
int mt7915_mcu_set_chan_info(struct mt7915_phy *phy, int cmd);
int mt7915_mcu_set_tx(struct mt7915_dev *dev, struct ieee80211_vif *vif);
int mt7915_mcu_update_edca(struct mt7915_dev *dev, void *req);
int mt7915_mcu_set_fixed_rate_ctrl(struct mt7915_dev *dev,
				   struct ieee80211_vif *vif,
				   struct ieee80211_sta *sta,
				   struct mt76_wcid *wcid,
				   void *data, u32 field);
int mt7915_mcu_set_eeprom(struct mt7915_dev *dev);
int mt7915_mcu_get_eeprom(struct mt7915_dev *dev, u32 offset, u8 *read_buf);
int mt7915_mcu_get_eeprom_free_block(struct mt7915_dev *dev, u8 *block_num);
int mt7915_mcu_set_mac(struct mt7915_dev *dev, int band, bool enable,
		       bool hdr_trans);
int mt7915_mcu_set_test_param(struct mt7915_dev *dev, u8 param, bool test_mode,
			      u8 en);
int mt7915_mcu_set_ser(struct mt7915_dev *dev, u8 action, u8 set, u8 band);
int mt7915_mcu_set_vow_drr_ctrl(struct mt7915_dev *dev, struct mt7915_sta *msta,
                                u32 subcmd);
int mt7915_mcu_set_vow_feature_ctrl(struct mt7915_dev *dev);
int mt7915_mcu_set_vow_band(struct mt7915_dev *dev, struct mt7915_vif *mvif);
void mt7915_vow_init_sta_bss_grp(struct mt7915_sta *sta);
int mt7915_mcu_set_sku_en(struct mt7915_phy *phy);
int mt7915_mcu_set_txpower_sku(struct mt7915_phy *phy);
int mt7915_mcu_get_txpower_sku(struct mt7915_phy *phy, s8 *txpower, int len,
			       u8 category);
int mt7915_mcu_set_txpower_frame_min(struct mt7915_phy *phy, s8 txpower);
int mt7915_mcu_set_txpower_frame(struct mt7915_phy *phy,
				 struct ieee80211_vif *vif,
				 struct ieee80211_sta *sta, s8 txpower);
int mt7915_mcu_set_txbf(struct mt7915_dev *dev, u8 action);
int mt7915_mcu_set_fcc5_lpn(struct mt7915_dev *dev, int val);
int mt7915_mcu_set_pulse_th(struct mt7915_dev *dev,
			    const struct mt7915_dfs_pulse *pulse);
int mt7915_mcu_set_radar_th(struct mt7915_dev *dev, int index,
			    const struct mt7915_dfs_pattern *pattern);
int mt7915_mcu_set_muru_ctrl(struct mt7915_dev *dev, u32 cmd, u32 val);
int mt7915_set_muru_cfg(struct mt7915_phy *phy, u8 mode, u8 val);
int mt7915_mcu_apply_group_cal(struct mt7915_dev *dev);
int mt7915_mcu_apply_tx_dpd(struct mt7915_phy *phy);
int mt7915_mcu_get_chan_mib_info(struct mt7915_phy *phy, bool chan_switch);
int mt7915_mcu_get_temperature(struct mt7915_phy *phy);
int mt7915_mcu_set_thermal_throttling(struct mt7915_phy *phy, u8 state);
int mt7915_mcu_set_thermal_protect(struct mt7915_phy *phy);
int mt7915_mcu_get_tx_rate(struct mt7915_phy *phy, u16 wcidx);
int mt7915_mcu_get_rx_rate(struct mt7915_phy *phy, struct ieee80211_vif *vif,
			   struct ieee80211_sta *sta, struct rate_info *rate);
int mt7915_mcu_rdd_background_enable(struct mt7915_phy *phy,
				     struct cfg80211_chan_def *chandef);
int mt7915_mcu_wed_wa_tx_stats(struct mt7915_dev *dev, u16 wcid,
			       struct mt7915_sta *sta);
int mt7915_get_tx_stat(struct mt7915_phy *phy, u16 wlan_idx);
int mt7915_mcu_rf_regval(struct mt7915_dev *dev, u32 regidx, u32 *val, bool set);
int mt7915_mcu_wa_cmd(struct mt7915_dev *dev, int cmd, u32 a1, u32 a2, u32 a3);
int mt7915_mcu_fw_log_2_host(struct mt7915_dev *dev, u8 type, u8 ctrl);
int mt7915_mcu_fw_dbg_ctrl(struct mt7915_dev *dev, u32 module, u8 level);
void mt7915_mcu_rx_event(struct mt7915_dev *dev, struct sk_buff *skb);
void mt7915_mcu_exit(struct mt7915_dev *dev);
void mt7915_mcu_wmm_pbc_work(struct work_struct *work);
int mt7915_mcu_enable_obss_spr(struct mt7915_phy *phy, u8 action, u8 val);
int mt7915_mcu_rdd_resume_tx(struct mt7915_phy *phy);

static inline u16 mt7915_wtbl_size(struct mt7915_dev *dev)
{
	if (is_mt7915(&dev->mt76) ||
	    (is_mt7981(&dev->mt76) && dev->limited_wtbl_size))
		return MT7915_WTBL_SIZE;

	return MT7916_WTBL_SIZE;
}

static inline bool mt7915_is_limited_wtbl(struct mt7915_dev *dev)
{
#define MT7915_WED_WCID_LIMIT	BIT(8)
	return MT7915_WTBL_STA_SIZE <= MT7915_WED_WCID_LIMIT;
}

static inline u16 mt7915_eeprom_size(struct mt7915_dev *dev)
{
	return is_mt7915(&dev->mt76) ? MT7915_EEPROM_SIZE : MT7916_EEPROM_SIZE;
}

void mt7915_dual_hif_set_irq_mask(struct mt7915_dev *dev, bool write_reg,
				  u32 clear, u32 set);

static inline void mt7915_irq_enable(struct mt7915_dev *dev, u32 mask)
{
	if (dev->hif2)
		mt7915_dual_hif_set_irq_mask(dev, false, 0, mask);
	else
		mt76_set_irq_mask(&dev->mt76, 0, 0, mask);

	tasklet_schedule(&dev->mt76.irq_tasklet);
}

static inline void mt7915_irq_disable(struct mt7915_dev *dev, u32 mask)
{
	if (dev->hif2)
		mt7915_dual_hif_set_irq_mask(dev, true, mask, 0);
	else
		mt76_set_irq_mask(&dev->mt76, MT_INT_MASK_CSR, mask, 0);
}

void mt7915_memcpy_fromio(struct mt7915_dev *dev, void *buf, u32 offset,
			  size_t len);

void mt7915_mac_init(struct mt7915_dev *dev);
u32 mt7915_mac_wtbl_lmac_addr(struct mt7915_dev *dev, u16 wcid, u8 dw);
bool mt7915_mac_wtbl_update(struct mt7915_dev *dev, int idx, u32 mask);
void mt7915_mac_reset_counters(struct mt7915_phy *phy);
void mt7915_mac_cca_stats_reset(struct mt7915_phy *phy);
void mt7915_mac_enable_nf(struct mt7915_dev *dev, bool ext_phy);
void mt7915_mac_write_txwi(struct mt76_dev *dev, __le32 *txwi,
			   struct sk_buff *skb, struct mt76_wcid *wcid, int pid,
			   struct ieee80211_key_conf *key,
			   enum mt76_txq_id qid, u32 changed);
void mt7915_mac_update_beacons(struct mt7915_phy *phy);
void mt7915_mac_set_timing(struct mt7915_phy *phy);
int mt7915_mac_sta_add(struct mt76_dev *mdev, struct ieee80211_vif *vif,
		       struct ieee80211_sta *sta);
int mt7915_mac_sta_event(struct mt76_dev *mdev, struct ieee80211_vif *vif,
			 struct ieee80211_sta *sta, enum mt76_sta_event ev);
void mt7915_mac_sta_remove(struct mt76_dev *mdev, struct ieee80211_vif *vif,
			   struct ieee80211_sta *sta);
void mt7915_mac_work(struct work_struct *work);
void mt7915_mac_reset_work(struct work_struct *work);
void mt7915_mac_dump_work(struct work_struct *work);
void mt7915_mac_sta_rc_work(struct work_struct *work);
void mt7915_mac_update_stats(struct mt7915_phy *phy);
int mt7915_mac_twt_teardown_flow(struct mt7915_dev *dev,
				 struct mt7915_sta *msta,
				 struct ieee80211_twt_teardown *td);
int mt7915_mac_add_twt_setup(struct ieee80211_hw *hw,
			     struct ieee80211_sta *sta, u8 link_id,
			     struct ieee80211_twt_setup *twt);
int mt7915_tx_prepare_skb(struct mt76_dev *mdev, void *txwi_ptr,
			  enum mt76_txq_id qid, struct mt76_wcid *wcid,
			  struct ieee80211_sta *sta,
			  struct mt76_tx_info *tx_info);
void mt7915_queue_rx_skb(struct mt76_dev *mdev, enum mt76_rxq_id q,
			 struct sk_buff *skb, u32 *info);
bool mt7915_rx_check(struct mt76_dev *mdev, void *data, int len);
void mt7915_stats_work(struct work_struct *work);
int mt76_dfs_start_rdd(struct mt7915_dev *dev, bool force);
int mt7915_dfs_init_radar_detector(struct mt7915_phy *phy);
void mt7915_set_stream_he_caps(struct mt7915_phy *phy);
void mt7915_set_stream_vht_txbf_caps(struct mt7915_phy *phy);
void mt7915_update_channel(struct mt76_phy *mphy);
int mt7915_mcu_muru_debug_set(struct mt7915_dev *dev, bool enable);
int mt7915_mcu_muru_debug_get(struct mt7915_phy *phy);
int mt7915_mcu_wed_enable_rx_stats(struct mt7915_dev *dev);
int mt7915_init_debugfs(struct mt7915_phy *phy);
void mt7915_debugfs_rx_fw_monitor(struct mt7915_dev *dev, const void *data, int len);
bool mt7915_debugfs_rx_log(struct mt7915_dev *dev, const void *data, int len);
#ifdef CONFIG_MAC80211_DEBUGFS
void mt7915_sta_add_debugfs(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
			    struct ieee80211_sta *sta, struct dentry *dir);
#endif
int mt7915_mmio_wed_init(struct mt7915_dev *dev, void *pdev_ptr,
			 bool pci, int *irq);

#ifdef CONFIG_MTK_VENDOR
void mt7915_set_wireless_amsdu(struct ieee80211_hw *hw, u8 en);
void mt7915_capi_sta_rc_work(void *data, struct ieee80211_sta *sta);
void mt7915_set_wireless_vif(void *data, u8 *mac, struct ieee80211_vif *vif);
void mt7915_mcu_set_rfeature_starec(void *data, struct mt7915_dev *dev,
		       struct ieee80211_vif *vif, struct ieee80211_sta *sta);
int mt7915_mcu_set_rfeature_trig_type(struct mt7915_phy *phy, u8 enable, u8 trig_type);
int mt7915_mcu_set_mu_dl_ack_policy(struct mt7915_phy *phy, u8 policy_num);
int mt7915_mcu_set_mu_prot_frame_th(struct mt7915_phy *phy, u32 val);
void mt7915_mcu_set_ppdu_tx_type(struct mt7915_phy *phy, u8 ppdu_type);
void mt7915_mcu_set_nusers_ofdma(struct mt7915_phy *phy, u8 type, u8 ofdma_user_cnt);
void mt7915_mcu_set_mimo(struct mt7915_phy *phy, u8 direction);
void mt7915_mcu_set_dynalgo(struct mt7915_phy *phy, u8 enable);
int mt7915_mcu_set_mu_edca(struct mt7915_phy *phy, u8 val);
void mt7915_mcu_set_cert(struct mt7915_phy *phy, u8 type);
int mt7915_mcu_set_cfg(struct mt7915_phy *phy, u8 cfg_info, u8 type);
void mt7915_mcu_set_bypass_smthint(struct mt7915_phy *phy, u8 val);
void mt7915_vendor_register(struct mt7915_phy *phy);
int mt7915_mcu_set_csi(struct mt7915_phy *phy, u8 mode,
		       u8 cfg, u8 v1, u32 v2, u8 *mac_addr, u32 sta_interval);
struct csi_mac_filter *mt7915_csi_mac_filter_find(struct mt7915_phy *phy, u8 *addr);
void mt7915_csi_mac_filter_clear(struct mt7915_phy *phy);
void mt7915_vendor_amnt_fill_rx(struct mt7915_phy *phy, struct sk_buff *skb);
int mt7915_vendor_amnt_sta_remove(struct mt7915_phy *phy,
				  struct ieee80211_sta *sta);
int mt7915_mcu_set_lpi(struct mt7915_phy *phy, bool en);
void mt7915_set_beacon_vif(void *data, u8 *mac, struct ieee80211_vif *vif);
#endif
int mt7915_mcu_set_edcca(struct mt7915_phy *phy, int mode, u8 *value, s8 compensation);
int mt7915_mcu_get_edcca(struct mt7915_phy *phy, u8 mode, s8 *value);
int mt7915_mcu_set_scs_en(struct mt7915_phy *phy, u8 enable);
void mt7915_mcu_scs_sta_poll(struct work_struct *work);
int mt7915_mcu_thermal_debug(struct mt7915_dev *dev, u8 mode, u8 action);
int mt7915_mcu_set_ps_ctrl(struct mt7915_dev *dev, u16 threshold);
int mt7915_mcu_set_tpo(struct mt7915_dev *dev, u8 type, u8 val);
void mt7915_low_power_config(struct mt7915_dev *dev);

#ifdef CONFIG_MTK_DEBUG
int mt7915_mtk_init_debugfs(struct mt7915_phy *phy, struct dentry *dir);
int mt7915_dbg_mcu_wa_cmd(struct mt7915_dev *dev, int cmd, u32 a1, u32 a2, u32 a3, bool wait_resp);
int mt7915_mcu_set_red(struct mt7915_dev *dev, bool enabled);
void mt7915_mcu_rx_sr_event(struct mt7915_dev *dev, struct sk_buff *skb);
void mt7915_dump_tmac_info(u8 *tmac_info);
int mt7915_mcu_set_txpower_level(struct mt7915_phy *phy, u8 drop_level);
void mt7915_packet_log_to_host(struct mt7915_dev *dev, const void *data, int len, int type, int des_len);
int mt7915_mcu_set_amsdu_algo(struct mt7915_dev *dev, u16 wcid, u8 enable);
int mt7915_mcu_sw_aci_set(struct mt7915_dev *dev, bool val);
const char *mt7915_eeprom_name(struct mt7915_dev *dev);
int mt7915_vow_pleinfo_read(struct mt7915_dev *dev);
int mt7915_mcu_set_rdd_log_config(struct mt7915_dev *dev, u8 val);
void mt7915_mcu_dump_radar_pulse(struct mt7915_dev *dev, void *rdd_report);

#define PKT_BIN_DEBUG_MAGIC	0xc8763123
enum {
	PKT_BIN_DEBUG_MCU,
	PKT_BIN_DEBUG_TXD,
	PKT_BIN_DEBUG_TX,
	PKT_BIN_DEBUG_RX,
	PKT_BIN_DEBUG_RX_RAW,
};

#endif

#ifdef CONFIG_NL80211_TESTMODE
void mt7915_tm_rf_test_event(struct mt7915_dev *dev, struct sk_buff *skb);
#endif

#if defined CONFIG_NL80211_TESTMODE || defined CONFIG_MTK_DEBUG
void mt7915_mcu_rx_bf_event(struct mt7915_dev *dev, struct sk_buff *skb);
int mt7915_mcu_bf_pfmu_tag_read(struct mt7915_phy *phy, u8 pfmu_id, bool bfer);
int mt7915_mcu_bf_starec_read(struct mt7915_phy *phy, u16 wlan_idx);
#endif

#endif
