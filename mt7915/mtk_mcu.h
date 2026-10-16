/* SPDX-License-Identifier: BSD-3-Clause-Clear */
/*
 * Copyright (C) 2026 MediaTek Inc.
 */

#ifndef __MT7915_MTK_MCU_H
#define __MT7915_MTK_MCU_H

#include "../mt76_connac_mcu.h"

struct mt7915_mcu_sr_basic_event {
	struct mt76_connac2_mcu_rxd rxd;

	u8 sub_event_id;
	u8 arg_num;
	u8 band_idx;
	u8 status;
	u8 rsv[4];
	__le32 value;
} __packed;

struct mt7915_mcu_sr_swsd_event {
	struct mt7915_mcu_sr_basic_event basic;
	u8 rsv[32];
	__le32 sr_tx_airtime[2];
	__le32 obss_airtime[2];
	__le32 my_tx_airtime[2];
	__le32 my_rx_airtime[2];
	__le32 channel_busy_time[2];
	__le32 total_airtime[2];
	__le32 total_airtime_ratio[2];
	__le32 obss_airtime_ratio[2];
	u8 rule[2];
	u8 rsv2[102];
} __packed;

struct mt7915_mcu_sr_hw_ind_event {
	struct mt7915_mcu_sr_basic_event basic;
	u8 rsv[2];
	__le16 non_srg_valid_cnt;
	u8 rsv2[4];
	__le16 inter_bss_ppdu_cnt;
	u8 rsv3[6];
	__le32 sr_ampdu_mpdu_cnt;
	__le32 sr_ampdu_mpdu_acked_cnt;
} __packed;

#define le_to_cpu(x)				\
	_Generic((x),				\
		 __u8: (u8)(x),			\
		 __le16: (u16)le16_to_cpu(x),	\
		 __le32: (u32)le32_to_cpu(x),	\
		 __le64: (u64)le64_to_cpu(x),	\
		 default: (x)			\
		)

enum radar_pulse_type {
	LONG_PULSE,
	SHORT_PULSE,
	HW_PULSE,
};

enum radar_type {
	RADAR_TYPE_FCC_1_JP_1,
	RADAR_TYPE_FCC_2,
	RADAR_TYPE_FCC_3,
	RADAR_TYPE_FCC_4,
	RADAR_TYPE_FCC_6,
	RADAR_TYPE_ETSI_1,
	RADAR_TYPE_ETSI_2,
	RADAR_TYPE_ETSI_3,
	RADAR_TYPE_ETSI_4,
	RADAR_TYPE_ETSI_5_2PRI,
	RADAR_TYPE_ETSI_5_3PRI,
	RADAR_TYPE_ETSI_6_2PRI,
	RADAR_TYPE_ETSI_6_3PRI,
	RADAR_TYPE_JP_2,
	RADAR_TYPE_JP_3,
	RADAR_TYPE_JP_4,
	RADAR_TYPE_KR_1,
	RADAR_TYPE_KR_2,
	RADAR_TYPE_KR_3,
	RADAR_TYPE_NUM,
};

struct pulse_buffer {
	__le32 start;
	__le16 pulse_width;
	__le16 pulse_power;

	union {
		struct {
			u8 mdrdy_flag;
			u8 rsv[3];
		} sw;
		struct {
			u8 sc_pass;
			u8 sw_reset;
			u8 mdrdy_flag;
			u8 tx_active;
		} hw;
	} type;
};

struct sw_radar_type {
	u8 detected;
	u8 enabled;
	u8 staggered;
	u8 crpn_min;
	u8 crpn_max;
	u8 crpr_min;
	u8 pw_min;
	u8 pw_max;
	u32 pri_min;
	u32 pri_max;
	u8 crbn_min;
	u8 crbn_max;
	u8 stgpn_min;
	u8 stgpn_max;
	u8 stgpr_min;
	/* Staggered PRF radar: min PRI diff between 1st and 2nd PRI */
	u32 stg_pri_diff_min;
};

#if defined CONFIG_NL80211_TESTMODE || defined CONFIG_MTK_DEBUG
struct mt7915_pfmu_tag1 {
	__le32 dw[7];
} __packed;

#define SET_T1(m, i, val)		le32p_replace_bits(&tag->t1.dw[i], val, \
							   PFMU_T1_DW##i##_##m)
#define SET_T2(m, i, val)		le32p_replace_bits(&tag->t2.dw[i], val,	\
							   PFMU_T2_DW##i##_##m)

/* tag1 DW0 */
#define PFMU_T1_DW0_PFMU_IDX		GENMASK(9, 0)
#define PFMU_T1_DW0_EBF			BIT(10)
#define PFMU_T1_DW0_DATA_BW		GENMASK(12, 11)
#define PFMU_T1_DW0_LM			GENMASK(14, 13)
#define PFMU_T1_DW0_IS_MU		BIT(15)
#define PFMU_T1_DW0_NR			GENMASK(18, 16)
#define PFMU_T1_DW0_NC			GENMASK(21, 19)
#define PFMU_T1_DW0_CODEBOOK		GENMASK(23, 22)
#define PFMU_T1_DW0_NGROUP		GENMASK(25, 24)
#define PFMU_T1_DW0_INVALID_PROF	BIT(28)
#define PFMU_T1_DW0_RMSD		GENMASK(31, 29)
/* tag1 DW1 (mem 1/2) and DW2 (mem 3/4) */
#define PFMU_T1_DW1_COL_ID_LO		GENMASK(5, 0)
#define PFMU_T1_DW1_ROW_ID_LO		GENMASK(15, 6)
#define PFMU_T1_DW1_COL_ID_HI		GENMASK(21, 16)
#define PFMU_T1_DW1_ROW_ID_HI		GENMASK(31, 22)
#define PFMU_T1_DW2_COL_ID_LO		GENMASK(5, 0)
#define PFMU_T1_DW2_ROW_ID_LO		GENMASK(15, 6)
#define PFMU_T1_DW2_COL_ID_HI		GENMASK(21, 16)
#define PFMU_T1_DW2_ROW_ID_HI		GENMASK(31, 22)
/* tag1 DW3 */
#define PFMU_T1_DW3_RU_START_ID		GENMASK(6, 0)
#define PFMU_T1_DW3_RU_END_ID		GENMASK(14, 8)
#define PFMU_T1_DW3_MOB_CAL_EN		BIT(16)
/* tag1 DW4 (sts0~3) and DW5 (sts4~7): one byte for each sts */
#define PFMU_T1_SNR_STS(n)		GENMASK(((n) % 4) * 8 + 7, ((n) % 4) * 8)

struct mt7915_pfmu_tag2 {
	__le32 dw[7];
} __packed;

/* tag2 DW0 */
#define PFMU_T2_DW0_SMART_ANT		GENMASK(23, 0)
#define PFMU_T2_DW0_SE_IDX		GENMASK(28, 24)
/* tag2 DW1 */
#define PFMU_T2_DW1_RMSD_THRES		GENMASK(10, 8)
#define PFMU_T2_DW1_IBF_TIMEOUT		GENMASK(23, 16)
/* tag2 DW2 */
#define PFMU_T2_DW2_IBF_DATA_BW		GENMASK(17, 16)
#define PFMU_T2_DW2_IBF_NC		GENMASK(20, 18)
#define PFMU_T2_DW2_IBF_NR		GENMASK(23, 21)
#define PFMU_T2_DW2_IBF_RU		GENMASK(31, 24)
/* tag2 DW3 */
#define PFMU_T2_DW3_MOB_DELTA_T		GENMASK(7, 0)
#define PFMU_T2_DW3_MOB_LQ_RESULT	GENMASK(14, 8)

struct mt7915_pfmu_tag {
	struct mt7915_pfmu_tag1 t1;
	struct mt7915_pfmu_tag2 t2;
};

struct mt7915_bf_status_hdr {
	u8 format_id;
	u8 bw;
	__le16 subcarrier_idx;
	u8 bfer;
	u8 rsv[3];
} __packed;

#define MAX_PHASE_GROUP_NUM	9

struct mt7915_txbf_phase_out {
	u8 c0_l;
	u8 c1_l;
	u8 c2_l;
	u8 c3_l;
	u8 c0_m;
	u8 c1_m;
	u8 c2_m;
	u8 c3_m;
	u8 c0_h;
	u8 c1_h;
	u8 c2_h;
	u8 c3_h;
	u8 c0_uh;
	u8 c1_uh;
	u8 c2_uh;
	u8 c3_uh;
};

struct mt7915_txbf_phase {
	u8 status;
	struct {
		u8 r0_uh;
		u8 r0_h;
		u8 r0_m;
		u8 r0_l;
		u8 r0_ul;
		u8 r1_uh;
		u8 r1_h;
		u8 r1_m;
		u8 r1_l;
		u8 r1_ul;
		u8 r2_uh;
		u8 r2_h;
		u8 r2_m;
		u8 r2_l;
		u8 r2_ul;
		u8 r3_uh;
		u8 r3_h;
		u8 r3_m;
		u8 r3_l;
		u8 r3_ul;
		u8 r2_uh_sx2;
		u8 r2_h_sx2;
		u8 r2_m_sx2;
		u8 r2_l_sx2;
		u8 r2_ul_sx2;
		u8 r3_uh_sx2;
		u8 r3_h_sx2;
		u8 r3_m_sx2;
		u8 r3_l_sx2;
		u8 r3_ul_sx2;
		u8 m_t0_h;
		u8 m_t1_h;
		u8 m_t2_h;
		u8 m_t2_h_sx2;
		u8 r0_reserved;
		u8 r1_reserved;
		u8 r2_reserved;
		u8 r3_reserved;
		u8 r2_sx2_reserved;
		u8 r3_sx2_reserved;
	} phase;
};

struct mt7915_pfmu_data {
	__le16 subc_idx;
	__le16 phi11;
	__le16 phi21;
	__le16 phi31;
};

struct mt7915_ibf_cal_info {
	u8 format_id;
	u8 group_l_m_n;
	u8 group;
	u8 sx2;
	u8 status;
	u8 cal_type;
	u8 _rsv[2];
	u8 buf[1000];
} __packed;

enum {
	IBF_PHASE_CAL_UNSPEC,
	IBF_PHASE_CAL_NORMAL,
	IBF_PHASE_CAL_VERIFY,
	IBF_PHASE_CAL_NORMAL_INSTRUMENT,
	IBF_PHASE_CAL_VERIFY_INSTRUMENT,
};

#define MT7915_TXBF_SUBCAR_NUM		64
#endif

#endif
