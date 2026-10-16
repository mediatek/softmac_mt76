/* SPDX-License-Identifier: BSD-3-Clause-Clear */
/*
 * Copyright (C) 2026 MediaTek Inc.
 */

#ifndef __MT7915_TESTMODE_H
#define __MT7915_TESTMODE_H

#include "mcu.h"

enum {
	MCU_ATE_SET_TRX = 0x1,
	MCU_ATE_SET_TSSI = 0x5,
	MCU_ATE_SET_DPD = 0x6,
	MCU_ATE_SET_RATE_POWER_OFFSET = 0x7,
	MCU_ATE_SET_THERMAL_COMP = 0x8,
	MCU_ATE_SET_FREQ_OFFSET = 0xa,
	MCU_ATE_SET_PHY_COUNT = 0x11,
	MCU_ATE_SET_SLOT_TIME = 0x13,
	MCU_ATE_CLEAN_TXQUEUE = 0x1c,
	MCU_ATE_SET_MU_RX_AID = 0x1e,
};

enum {
	TX_POWER_SET_ATE_MODE = 0x6,
	TX_POWER_SET_TARGET_POWER = 0xf,
};

struct mt7915_tm_trx {
	u8 type;
	u8 enable;
	u8 band;
	u8 rsv;
}  __packed;

struct mt7915_tm_freq_offset {
	u8 band;
	__le32 freq_offset;
}  __packed;

struct mt7915_tm_slot_time {
	u8 slot_time;
	u8 sifs;
	u8 rifs;
	u8 _rsv;
	__le16 eifs;
	u8 band;
	u8 _rsv1[5];
}  __packed;

struct mt7915_tm_clean_txq {
	bool sta_pause;
	u8 wcid;	/* 256 sta */
	u8 band;
	u8 rsv;
}  __packed;

struct mt7915_tm_cfg {
	u8 enable;
	u8 band;
	u8 _rsv[2];
}  __packed;

struct mt7915_tm_mu_rx_aid {
	__le32 band;
	__le16 aid;
} __packed;

struct mt7915_tm_cmd {
	u8 testmode_en;
	u8 param_idx;
	u8 _rsv[2];
	union {
		__le32 data;
		struct mt7915_tm_trx trx;
		struct mt7915_tm_freq_offset freq;
		struct mt7915_tm_slot_time slot;
		struct mt7915_tm_clean_txq clean;
		struct mt7915_tm_cfg cfg;
		struct mt7915_tm_mu_rx_aid rx_aid;
		u8 test[72];
	} param;
} __packed;

enum {
	TM_MAC_TX = 1,
	TM_MAC_RX,
	TM_MAC_TXRX,
	TM_MAC_TXRX_RXV,
	TM_MAC_RXV,
	TM_MAC_RX_RXV,
};

struct tm_tx_cont {
	u8 control_ch;
	u8 center_ch;
	u8 bw;
	u8 tx_ant;
	__le16 rateval;
	u8 band;
	u8 txfd_mode;
} __packed;

struct tm_cal_param {
	__le32 func_data;
	u8 band_idx;
} __packed;

struct mt7915_tm_rf_test {
	u8 action;
	u8 icap_len;
	u8 _rsv[2];
	union {
		__le32 op_mode;
		__le32 freq;

		struct {
			__le32 func_idx;
			union {
				__le32 func_data;
				__le32 cal_dump;

				struct tm_tx_cont tx_cont;
				struct tm_cal_param cal_param;

				u8 _pad[80];
			} param;
		} rf;
	} op;
} __packed;

struct mt7915_tm_rf_test_result {
	struct mt76_connac2_mcu_rxd rxd;

	__le32 func_idx;
	__le32 payload_len;
	DECLARE_FLEX_ARRAY(u8, event);
} __packed;

struct mt7915_tm_rf_test_data {
	__le32 cal_idx;
	__le32 cal_type;
	DECLARE_FLEX_ARRAY(u8, data);
} __packed;

enum {
	RF_OPER_NORMAL,
	RF_OPER_RF_TEST,
	RF_OPER_ICAP,
	RF_OPER_ICAP_OVERLAP,
	RF_OPER_WIFI_SPECTRUM,
};

enum {
	RF_ACT_SWITCH_MODE,
	RF_ACT_IN_RFTEST,
};

#define RF_TEST_ICAP_LEN	120

enum {
	RF_TEST_RE_CAL = 0x01,
	RF_TEST_TX_CONT_START = 0x05,
	RF_TEST_TX_CONT_STOP = 0x06,
};

#define RF_DPD_FLAT_CAL		BIT(28)
#define RF_PRE_CAL		BIT(29)
#define RF_DPD_FLAT_5G_CAL	GENMASK(29, 28)
#define RF_DPD_FLAT_6G_CAL	(BIT(30) | BIT(28))

enum {
	TAM_ARB_OP_MODE_NORMAL = 1,
	TAM_ARB_OP_MODE_TEST,
	TAM_ARB_OP_MODE_FORCE_SU = 5,
};

struct mt7915_tm_rx_stat_band {
	u8 category;

	/* mac */
	__le16 fcs_err;
	__le16 len_mismatch;
	__le16 fcs_succ;
	__le32 mdrdy_cnt;
	/* phy */
	__le16 fcs_err_cck;
	__le16 fcs_err_ofdm;
	__le16 pd_cck;
	__le16 pd_ofdm;
	__le16 sig_err_cck;
	__le16 sfd_err_cck;
	__le16 sig_err_ofdm;
	__le16 tag_err_ofdm;
	__le16 mdrdy_cnt_cck;
	__le16 mdrdy_cnt_ofdm;
} __packed;

enum {
	RDD_SET_IPI_CR_INIT,		/* CR initialization */
	RDD_SET_IPI_HIST_RESET,		/* Reset IPI histogram counter */
	RDD_SET_IDLE_POWER,		/* Idle power info */
	RDD_SET_IPI_HIST_NUM
};

enum {
	RDD_IPI_HIST_0,			/* IPI count for power <= -92 (dBm) */
	RDD_IPI_HIST_1,			/* IPI count for -92 < power <= -89 (dBm) */
	RDD_IPI_HIST_2,			/* IPI count for -89 < power <= -86 (dBm) */
	RDD_IPI_HIST_3,			/* IPI count for -86 < power <= -83 (dBm) */
	RDD_IPI_HIST_4,			/* IPI count for -83 < power <= -80 (dBm) */
	RDD_IPI_HIST_5,			/* IPI count for -80 < power <= -75 (dBm) */
	RDD_IPI_HIST_6,			/* IPI count for -75 < power <= -70 (dBm) */
	RDD_IPI_HIST_7,			/* IPI count for -70 < power <= -65 (dBm) */
	RDD_IPI_HIST_8,			/* IPI count for -65 < power <= -60 (dBm) */
	RDD_IPI_HIST_9,			/* IPI count for -60 < power <= -55 (dBm) */
	RDD_IPI_HIST_10,		/* IPI count for -55 < power        (dBm) */
	RDD_IPI_FREE_RUN_CNT,		/* IPI count for counter++ per 8 us */
	RDD_IPI_HIST_ALL_CNT,		/* Get all IPI */
	RDD_IPI_HIST_0_TO_10_CNT,	/* Get IPI histogram 0 to 10 */
	RDD_IPI_HIST_2_TO_10_CNT,	/* Get IPI histogram 2 to 10 */
	RDD_TX_ASSERT_TIME,		/* Get band 1 TX assert time */
	RDD_IPI_HIST_NUM
};

#define RDD_MAX_ANTENNA_NUM		8
#define POWER_INDICATE_HIST_MAX		RDD_IPI_FREE_RUN_CNT
#define IPI_HIST_TYPE_NUM		(POWER_INDICATE_HIST_MAX + 1)

struct mt7915_tm_rdd_ipi_ctrl {
	u8 ipi_hist_idx;
	u8 band_idx;
	u8 rsv[2];
	__le32 ipi_hist_val[IPI_HIST_TYPE_NUM];
	__le32 tx_assert_time;				/* unit: us */
} __packed;

struct mt7915_tm_rdd_ipi_scan {
	__le32 ipi_hist_val[RDD_MAX_ANTENNA_NUM][POWER_INDICATE_HIST_MAX];
	u8 band_idx;
	u8 rsv[2];
	__le32 tx_assert_time;				/* unit: us */
} __packed;

struct mt7915_tm_rdd_ipi_data {
	union {
		struct mt7915_tm_rdd_ipi_ctrl ctrl;
		struct mt7915_tm_rdd_ipi_scan scan;
	};
	bool is_ctrl;					/* use ipi_ctrl or ipi_scan */
	u8 start_antenna;
	u8 antenna_num;
} __packed;

struct mt7915_tm_muru_comm {
	u8 ppdu_format;
	u8 sch_type;
	u8 band;
	u8 wmm_idx;
	u8 spe_idx;
	u8 proc_type;
} __packed;

struct mt7915_tm_muru_dl_usr {
	__le16 wlan_idx;
	u8 ru_alloc_seg;
	u8 ru_idx;
	u8 ldpc;
	u8 nss;
	u8 mcs;
	u8 mu_group_idx;
	u8 vht_groud_id;
	u8 vht_up;
	u8 he_start_stream;
	u8 he_mu_spatial;
	u8 ack_policy;
	__le16 tx_power_alpha;
} __packed;

struct mt7915_tm_muru_dl {
	u8 user_num;
	u8 tx_mode;
	u8 bw;
	u8 gi;
	u8 ltf;
	/* sigB */
	u8 mcs;
	u8 dcm;
	u8 cmprs;

	u8 tx_power;
	u8 ru[8];
	u8 c26[2];
	u8 ack_policy;

	struct mt7915_tm_muru_dl_usr usr[16];
} __packed;

struct mt7915_tm_muru_ul_usr {
	__le16 wlan_idx;
	u8 ru_alloc;
	u8 ru_idx;
	u8 ldpc;
	u8 nss;
	u8 mcs;
	u8 target_rssi;
	__le32 trig_pkt_size;
} __packed;

struct mt7915_tm_muru_ul {
	u8 user_num;

	/* UL TX */
	u8 trig_type;
	__le16 trig_cnt;
	__le16 trig_intv;
	u8 bw;
	u8 gi_ltf;
	__le16 ul_len;
	u8 pad;
	u8 trig_ta[ETH_ALEN];
	u8 ru[8];
	u8 c26[2];

	struct mt7915_tm_muru_ul_usr usr[16];
	/* HE TB RX Debug */
	__le32 rx_hetb_nonsf_en_bitmap;
	__le32 rx_hetb_cfg[2];

	/* DL TX */
	u8 ba_type;
} __packed;

struct mt7915_tm_muru {
	__le32 cfg_comm;
	__le32 cfg_dl;
	__le32 cfg_ul;

	struct mt7915_tm_muru_comm comm;
	struct mt7915_tm_muru_dl dl;
	struct mt7915_tm_muru_ul ul;
} __packed;

#define MURU_PPDU_HE_MU			BIT(3)

/* DL Config */
#define MURU_DL_BW			BIT(0)
#define MURU_DL_GI			BIT(1)
#define MURU_DL_TX_MODE			BIT(2)
#define MURU_DL_TONE_PLAN		BIT(3)
#define MURU_DL_USER_CNT		BIT(4)
#define MURU_DL_LTF			BIT(5)
#define MURU_DL_SIGB_MCS		BIT(6)
#define MURU_DL_SIGB_DCM		BIT(7)
#define MURU_DL_SIGB_CMPRS		BIT(8)
#define MURU_DL_ACK_POLICY		BIT(9)
#define MURU_DL_TXPOWER			BIT(10)
/* DL Per User Config */
#define MURU_DL_USER_WLAN_ID		BIT(16)
#define MURU_DL_USER_COD		BIT(17)
#define MURU_DL_USER_MCS		BIT(18)
#define MURU_DL_USER_NSS		BIT(19)
#define MURU_DL_USER_RU_ALLOC		BIT(20)
#define MURU_DL_USER_MUMIMO_GRP		BIT(21)
#define MURU_DL_USER_MUMIMO_VHT		BIT(22)
#define MURU_DL_USER_ACK_POLICY		BIT(23)
#define MURU_DL_USER_MUMIMO_HE		BIT(24)
#define MURU_DL_USER_PWR_ALPHA		BIT(25)
#define MURU_DL_SET			(GENMASK(7, 0) | GENMASK(20, 16) | BIT(25))

#define TXBF_DUT_MAC_SUBADDR		0x22
#define TXBF_GOLDEN_MAC_SUBADDR		0x11

enum sounding_mode {
	SU_SOUNDING,
	MU_SOUNDING,
	SU_PERIODIC_SOUNDING,
	MU_PERIODIC_SOUNDING,
	BF_PROCESSING,
	TXCMD_NONTB_SU_SOUNDING,
	TXCMD_VHT_MU_SOUNDING,
	TXCMD_TB_PER_BRP_SOUNDING,
	TXCMD_TB_SOUNDING,

	/* keep last */
	NUM_SOUNDING_MODE,
	SOUNDING_MODE_MAX = NUM_SOUNDING_MODE - 1,
};

#endif
