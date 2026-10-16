/* SPDX-License-Identifier: BSD-3-Clause-Clear */
/*
 * Copyright (C) 2026 MediaTek Inc.
 */

#include "mt7915.h"
#include "mac.h"
#include "mcu.h"
#include "testmode.h"
#include "eeprom.h"
#include "mtk_mcu.h"

enum {
	TM_CHANGED_TXPOWER,
	TM_CHANGED_FREQ_OFFSET,
	TM_CHANGED_SKU_EN,
	TM_CHANGED_AID,
	TM_CHANGED_CFG,
	TM_CHANGED_TXBF_ACT,
	TM_CHANGED_OFF_CHAN_CH,
	TM_CHANGED_OFF_CHAN_CENTER_CH,
	TM_CHANGED_OFF_CHAN_BW,
	TM_CHANGED_IPI_THRESHOLD,
	TM_CHANGED_IPI_PERIOD,
	TM_CHANGED_IPI_RESET,

	/* must be last */
	NUM_TM_CHANGED
};

static const u8 tm_change_map[] = {
	[TM_CHANGED_TXPOWER] = MT76_TM_ATTR_TX_POWER,
	[TM_CHANGED_FREQ_OFFSET] = MT76_TM_ATTR_FREQ_OFFSET,
	[TM_CHANGED_SKU_EN] = MT76_TM_ATTR_SKU_EN,
	[TM_CHANGED_AID] = MT76_TM_ATTR_AID,
	[TM_CHANGED_CFG] = MT76_TM_ATTR_CFG,
	[TM_CHANGED_TXBF_ACT] = MT76_TM_ATTR_TXBF_ACT,
	[TM_CHANGED_OFF_CHAN_CH] = MT76_TM_ATTR_OFF_CH_SCAN_CH,
	[TM_CHANGED_OFF_CHAN_CENTER_CH] = MT76_TM_ATTR_OFF_CH_SCAN_CENTER_CH,
	[TM_CHANGED_OFF_CHAN_BW] = MT76_TM_ATTR_OFF_CH_SCAN_BW,
	[TM_CHANGED_IPI_THRESHOLD] = MT76_TM_ATTR_IPI_THRESHOLD,
	[TM_CHANGED_IPI_PERIOD] = MT76_TM_ATTR_IPI_PERIOD,
	[TM_CHANGED_IPI_RESET] = MT76_TM_ATTR_IPI_RESET,
};

static void mt7915_tm_ipi_work(struct work_struct *work);
static int mt7915_tm_set_entry(struct mt7915_phy *phy);

static int
mt7915_tm_check_antenna(struct mt7915_phy *phy)
{
	struct mt76_testmode_data *td = &phy->mt76->test;
	u32 chainmask = mt7915_band_chainmask(phy);
	struct mt7915_dev *dev = phy->dev;

	if (td->tx_antenna_mask & ~chainmask) {
		dev_err(dev->mt76.dev,
			"tx antenna mask %d exceeds hardware limitation (chainmask %d)\n",
			td->tx_antenna_mask, chainmask);
		return -EINVAL;
	}

	return 0;
}

static int
mt7915_tm_set_tx_power(struct mt7915_phy *phy)
{
	struct mt76_phy *mphy = phy->mt76;
	struct cfg80211_chan_def *chandef = &mphy->chandef;
	struct mt76_testmode_data *td = &mphy->test;
	struct mt7915_dev *dev = phy->dev;
	struct {
		u8 format_id;
		u8 band_idx;
		s8 tx_power;
		u8 ant_idx;	/* Only 0 is valid */
		u8 center_chan;
		u8 rsv[3];
	} __packed req = {
		.format_id = TX_POWER_SET_TARGET_POWER,
		.band_idx = mphy->band_idx,
		.center_chan = ieee80211_frequency_to_channel(chandef->center_freq1),
	};

	/* Tx power of the other antennas are the same as antenna 0 */
	if (mt76_testmode_enabled(mphy))
		req.tx_power = td->tx_power[0];

	return mt76_mcu_send_msg(&dev->mt76,
				 MCU_EXT_CMD(TX_POWER_FEATURE_CTRL),
				 &req, sizeof(req), false);
}

static int
mt7915_tm_mode_ctrl(struct mt7915_dev *dev, bool enable)
{
	struct {
		u8 format_id;
		bool enable;
		u8 rsv[2];
	} __packed req = {
		.format_id = TX_POWER_SET_ATE_MODE,
		.enable = enable,
	};

	return mt76_mcu_send_msg(&dev->mt76,
				 MCU_EXT_CMD(TX_POWER_FEATURE_CTRL),
				 &req, sizeof(req), false);
}

static int
mt7915_tm_set_trx(struct mt7915_phy *phy, int type, bool en)
{
	struct mt7915_dev *dev = phy->dev;
	struct mt7915_tm_cmd req = {
		.testmode_en = 1,
		.param_idx = MCU_ATE_SET_TRX,
		.param.trx.type = type,
		.param.trx.enable = en,
		.param.trx.band = phy->mt76->band_idx,
	};

	return mt76_mcu_send_msg(&dev->mt76, MCU_EXT_CMD(ATE_CTRL), &req,
				 sizeof(req), false);
}

static int
mt7915_tm_set_cfg(struct mt7915_phy *phy)
{
	static const u8 cfg_cmd[] = {
		[MT76_TM_CFG_TYPE_TSSI] = MCU_ATE_SET_TSSI,
		[MT76_TM_CFG_TYPE_DPD] = MCU_ATE_SET_DPD,
		[MT76_TM_CFG_TYPE_RATE_POWER_OFFSET] = MCU_ATE_SET_RATE_POWER_OFFSET,
		[MT76_TM_CFG_TYPE_THERMAL_COMP] = MCU_ATE_SET_THERMAL_COMP,
	};
	struct mt76_testmode_data *td = &phy->mt76->test;
	struct mt7915_dev *dev = phy->dev;
	struct mt7915_tm_cmd req = {
		.testmode_en = mt76_testmode_enabled(phy->mt76),
		.param_idx = cfg_cmd[td->cfg.type],
		.param.cfg.enable = td->cfg.enable,
		.param.cfg.band = phy->mt76->band_idx,
	};

	return mt76_mcu_send_msg(&dev->mt76, MCU_EXT_CMD(ATE_CTRL), &req,
				 sizeof(req), false);
}

static int
mt7915_tm_set_freq_offset(struct mt7915_phy *phy, bool en, u32 val)
{
	struct mt7915_dev *dev = phy->dev;
	struct mt7915_tm_cmd req = {
		.testmode_en = en,
		.param_idx = MCU_ATE_SET_FREQ_OFFSET,
		.param.freq.band = phy->mt76->band_idx,
		.param.freq.freq_offset = cpu_to_le32(val),
	};

	return mt76_mcu_send_msg(&dev->mt76, MCU_EXT_CMD(ATE_CTRL), &req,
				 sizeof(req), false);
}

static int
mt7915_tm_set_phy_count(struct mt7915_phy *phy, u8 control)
{
	struct mt7915_dev *dev = phy->dev;
	struct mt7915_tm_cmd req = {
		.testmode_en = 1,
		.param_idx = MCU_ATE_SET_PHY_COUNT,
		.param.cfg.enable = control,
		.param.cfg.band = phy->mt76->band_idx,
	};

	return mt76_mcu_send_msg(&dev->mt76, MCU_EXT_CMD(ATE_CTRL), &req,
				 sizeof(req), false);
}

static int
mt7915_tm_set_slot_time(struct mt7915_phy *phy, u8 slot_time, u8 sifs)
{
#define TM_RIFS_TIME		2
#define TM_EIFS_TIME		60
	struct mt7915_dev *dev = phy->dev;
	struct mt7915_tm_cmd req = {
		.testmode_en = mt76_testmode_enabled(phy->mt76),
		.param_idx = MCU_ATE_SET_SLOT_TIME,
		.param.slot.slot_time = slot_time,
		.param.slot.sifs = sifs,
		.param.slot.rifs = TM_RIFS_TIME,
		.param.slot.eifs = cpu_to_le16(TM_EIFS_TIME),
		.param.slot.band = phy->mt76->band_idx,
	};

	return mt76_mcu_send_msg(&dev->mt76, MCU_EXT_CMD(ATE_CTRL), &req,
				 sizeof(req), false);
}

static int
mt7915_tm_clean_hwq(struct mt7915_phy *phy)
{
	struct mt76_testmode_entry_data *ed;
	struct mt7915_dev *dev = phy->dev;
	struct mt7915_tm_cmd req = {
		.testmode_en = 1,
		.param_idx = MCU_ATE_CLEAN_TXQUEUE,
		.param.clean.band = phy->mt76->band_idx,
	};
	struct mt76_wcid *wcid;

	mt76_tm_for_each_entry(phy->mt76, wcid, ed) {
		int ret;

		req.param.clean.wcid = wcid->idx;
		ret = mt76_mcu_send_msg(&dev->mt76, MCU_EXT_CMD(ATE_CTRL),
					&req, sizeof(req), false);
		if (ret)
			return ret;
	}

	return 0;
}

static int
mt7915_tm_set_tam_arb(struct mt7915_phy *phy, bool enable, bool mu)
{
	struct mt7915_dev *dev = phy->dev;
	u32 op_mode;

	if (!enable)
		op_mode = TAM_ARB_OP_MODE_NORMAL;
	else if (mu)
		op_mode = TAM_ARB_OP_MODE_TEST;
	else
		op_mode = TAM_ARB_OP_MODE_FORCE_SU;

	return mt7915_mcu_set_muru_ctrl(dev, MURU_SET_ARB_OP_MODE, op_mode);
}

static int
mt7915_tm_set_wmm_qid(struct mt7915_phy *phy, u8 wmm_idx,
		      u8 aifs, u8 cw, u8 tx_cmd)
{
	struct mt7915_mcu_tx req = {
		.valid = true,
		.mode = tx_cmd,
		.total = 1,
	};
	u8 qid = mt76_connac_lmac_mapping(IEEE80211_AC_BE);
	struct edca *e = &req.edca[0];

	e->queue = qid + wmm_idx * MT76_CONNAC_MAX_WMM_SETS;
	e->set = WMM_PARAM_SET;

	e->aifs = aifs;
	e->cw_min = cw;
	e->cw_max = cpu_to_le16(cw);
	e->txop = cpu_to_le16(0);

	return mt7915_mcu_update_edca(phy->dev, &req);
}

static void
mt7915_tm_set_ifs(struct mt7915_phy *phy, u8 slot_time, u8 sifs)
{
#define CLOCK_TIME		50	/* ns */
#define BBP_PROC_TIME		1500	/* ns */
#define US_TO_NS(_val)		(_val * 1000)
	struct mt7915_dev *dev = phy->dev;
	u32 txv_time, i2t_time, tr2t_time;
	u8 band = phy->mt76->band_idx;

	txv_time = mt76_get_field(dev, MT_TMAC_ATCR(band),
				  MT_TMAC_ATCR_TXV_TOUT) * CLOCK_TIME;
	i2t_time = (US_TO_NS(slot_time) - txv_time - BBP_PROC_TIME) / CLOCK_TIME;
	tr2t_time = (US_TO_NS(sifs) - txv_time - BBP_PROC_TIME) / CLOCK_TIME;
	mt76_set(dev, MT_TMAC_TRCR0(band),
		 FIELD_PREP(MT_TMAC_TRCR0_TR2T_CHK, tr2t_time) |
		 FIELD_PREP(MT_TMAC_TRCR0_I2T_CHK, i2t_time));
}

static int
mt7915_tm_set_ipg_params(struct mt7915_phy *phy, u32 ipg, bool bf_sounding)
{
#define TM_SIG_EXT		6
#define TM_DEFAULT_SLOT_TIME	9
#define TM_DEFAULT_SIFS		10
#define TM_MAX_SIFS		127
#define TM_MAX_AIFSN		0xf
#define TM_MIN_AIFSN		0x1
#define TM_DEFAULT_CW		1
#define TM_MAX_CW		0x10
	struct mt76_testmode_data *td = &phy->mt76->test;
	u8 sig_ext = (td->tx_rate_mode != MT76_TM_TX_MODE_CCK) ? TM_SIG_EXT : 0;
	u8 aifsn = TM_MIN_AIFSN, cw = 0, sifs = TM_DEFAULT_SIFS;
	const u8 slot_time = TM_DEFAULT_SLOT_TIME;
	struct mt7915_vif *mvif;
	bool tx_cmd;
	int ret;

	/*
	 * ipg = sig_ext + sifs + aifsn * slot_time + (2^cw - 1) * slot_time
	 * The minimum ipg should be sig_ext + sifs + slot_time
	 */
	if (!ipg || ipg < sig_ext + sifs + slot_time)
		goto done;

	ipg -= sig_ext;
	if (ipg > (TM_MAX_SIFS + slot_time)) {
		/* large ipg: decompose into CW, then AIFSN, and residual SIFS */
		u32 slots = (ipg + slot_time) / slot_time;

		cw = min_t(u8, ilog2(slots), TM_MAX_CW);
		ipg -= (BIT(cw) - 1) * slot_time;

		aifsn = min_t(u8, ipg / slot_time, TM_MAX_AIFSN);
		ipg -= aifsn * slot_time;

		sifs = clamp_t(u8, ipg, TM_DEFAULT_SIFS, TM_MAX_SIFS);
	} else {
		/* small ipg: absorb directly into SIFS without backoff */
		sifs = ipg - slot_time;
	}

done:
	mt7915_tm_set_ifs(phy, slot_time, sifs);
	ret = mt7915_tm_set_slot_time(phy, slot_time, sifs);
	if (ret)
		return ret;

	/* HE MU data and iBF/eBF sounding packet use TXCMD */
	tx_cmd = (td->tx_rate_mode == MT76_TM_TX_MODE_HE_MU) || bf_sounding;
	mvif = (struct mt7915_vif *)phy->monitor_vif->drv_priv;

	return mt7915_tm_set_wmm_qid(phy, mvif->mt76.wmm_idx, aifsn, cw, tx_cmd);
}

static int
mt7915_tm_set_tx_len(struct mt7915_phy *phy, u32 tx_time)
{
	struct mt76_phy *mphy = phy->mt76;
	struct mt76_testmode_data *td = &mphy->test;
	struct ieee80211_supported_band *sband;
	struct rate_info rate = {};
	u16 flags = 0, tx_len;
	u32 bitrate;
	int ret;
	u8 idx;

	if (!tx_time)
		return 0;

	rate.mcs = td->tx_rate_idx;
	rate.nss = td->tx_rate_nss;

	switch (td->tx_rate_mode) {
	case MT76_TM_TX_MODE_CCK:
	case MT76_TM_TX_MODE_OFDM:
		if (mphy->chandef.chan->band == NL80211_BAND_5GHZ)
			sband = &mphy->sband_5g.sband;
		else if (mphy->chandef.chan->band == NL80211_BAND_6GHZ)
			sband = &mphy->sband_6g.sband;
		else
			sband = &mphy->sband_2g.sband;

		idx = rate.mcs;
		if (td->tx_rate_mode == MT76_TM_TX_MODE_OFDM &&
		    mphy->chandef.chan->band == NL80211_BAND_2GHZ)
			idx += 4;
		if (idx >= sband->n_bitrates)
			return -EINVAL;

		rate.legacy = sband->bitrates[idx].bitrate;
		break;
	case MT76_TM_TX_MODE_HT:
		flags |= RATE_INFO_FLAGS_MCS;

		if (td->tx_rate_sgi)
			flags |= RATE_INFO_FLAGS_SHORT_GI;
		break;
	case MT76_TM_TX_MODE_VHT:
		flags |= RATE_INFO_FLAGS_VHT_MCS;

		if (td->tx_rate_sgi)
			flags |= RATE_INFO_FLAGS_SHORT_GI;
		break;
	case MT76_TM_TX_MODE_HE_SU:
	case MT76_TM_TX_MODE_HE_EXT_SU:
	case MT76_TM_TX_MODE_HE_TB:
	case MT76_TM_TX_MODE_HE_MU:
		rate.he_gi = td->tx_rate_sgi;
		flags |= RATE_INFO_FLAGS_HE_MCS;
		break;
	default:
		break;
	}
	rate.flags = flags;

	switch (mphy->chandef.width) {
	case NL80211_CHAN_WIDTH_160:
	case NL80211_CHAN_WIDTH_80P80:
		rate.bw = RATE_INFO_BW_160;
		break;
	case NL80211_CHAN_WIDTH_80:
		rate.bw = RATE_INFO_BW_80;
		break;
	case NL80211_CHAN_WIDTH_40:
		rate.bw = RATE_INFO_BW_40;
		break;
	default:
		rate.bw = RATE_INFO_BW_20;
		break;
	}

	bitrate = cfg80211_calculate_bitrate(&rate);
	tx_len = bitrate * tx_time / 10 / 8;

	ret = mt76_testmode_init_skb(phy->mt76, tx_len, &td->tx_skb, td->addr);
	if (ret)
		return ret;

	return 0;
}

static void
mt7915_tm_reg_backup_restore(struct mt7915_phy *phy)
{
#define REG_BAND(_reg)					\
		{ .band[0] = MT_##_reg(0),		\
		  .band[1] = MT_##_reg(1),		\
		  .valid = true, }
#define REG_BAND_IDX(_reg, _idx) 			\
		{ .band[0] = MT_##_reg(0, _idx),	\
		  .band[1] = MT_##_reg(1, _idx),	\
		  .valid = true, }
	struct mt7915_dev *dev = phy->dev;
	struct mt76_phy *mphy = phy->mt76;
	struct reg_band {
		u32 band[2];
		bool valid;
	};
	struct reg_band backup_list[] = {
		REG_BAND_IDX(AGG_PCR0, 0),
		REG_BAND_IDX(AGG_PCR0, 1),
		REG_BAND_IDX(AGG_AWSCR0, 0),
		REG_BAND_IDX(AGG_AWSCR0, 1),
		REG_BAND_IDX(AGG_AWSCR0, 2),
		REG_BAND_IDX(AGG_AWSCR0, 3),
		REG_BAND(AGG_MRCR),
		REG_BAND(TMAC_TFCR0),
		REG_BAND(TMAC_TCR0),
		REG_BAND(TMAC_TCR2),
		REG_BAND(AGG_ATCR1),
		REG_BAND(AGG_ATCR3),
		REG_BAND(TMAC_TRCR0),
		REG_BAND(TMAC_ICR0),
		REG_BAND_IDX(ARB_DRNGR0, 0),
		REG_BAND_IDX(ARB_DRNGR0, 1),
		REG_BAND(WF_RFCR),
		REG_BAND(WF_RFCR1),
		{ .band[0] = MT_MDP_TOP_DBG_WDT_CTRL,
		  .band[1] = MT_MDP_TOP_DBG_WDT_CTRL,
		  .valid = is_mt7916(&dev->mt76), },
		{ .band[0] = MT_MDP_TOP_DBG_CTRL,
		  .band[1] = MT_MDP_TOP_DBG_CTRL,
		  .valid = is_mt7916(&dev->mt76), },
	};
	int n_regs = ARRAY_SIZE(backup_list);
	u32 *b = phy->reg_backup, val;
	u8 band = mphy->band_idx;
	int i;

	if (!mt76_testmode_enabled(mphy)) {
		if (!b)
			return;

		for (i = 0; i < n_regs; i++) {
			u32 reg = backup_list[i].band[band];

			if (reg && backup_list[i].valid)
				mt76_wr(dev, reg, b[i]);
		}
		return;
	}

	if (!b) {
		b = devm_kzalloc(dev->mt76.dev, sizeof(*b) * n_regs, GFP_KERNEL);
		if (!b)
			return;

		phy->reg_backup = b;
		for (i = 0; i < n_regs; i++)
			if (backup_list[i].valid)
				b[i] = mt76_rr(dev, backup_list[i].band[band]);
	}

	mt76_clear(dev, MT_AGG_PCR0(band, 0), MT_AGG_PCR0_MM_PROT |
		   MT_AGG_PCR0_GF_PROT | MT_AGG_PCR0_ERP_PROT |
		   MT_AGG_PCR0_VHT_PROT | MT_AGG_PCR0_BW20_PROT |
		   MT_AGG_PCR0_BW40_PROT | MT_AGG_PCR0_BW80_PROT);
	mt76_set(dev, MT_AGG_PCR0(band, 0), MT_AGG_PCR0_PTA_WIN_DIS);

	if (is_mt7915(&dev->mt76))
		val = MT_AGG_PCR1_RTS0_NUM_THRES | MT_AGG_PCR1_RTS0_LEN_THRES;
	else
		val = MT_AGG_PCR1_RTS0_NUM_THRES_MT7916 |
		      MT_AGG_PCR1_RTS0_LEN_THRES_MT7916;

	mt76_wr(dev, MT_AGG_PCR0(band, 1), val);

	mt76_clear(dev, MT_AGG_MRCR(band), MT_AGG_MRCR_BAR_CNT_LIMIT |
		   MT_AGG_MRCR_LAST_RTS_CTS_RN | MT_AGG_MRCR_RTS_FAIL_LIMIT |
		   MT_AGG_MRCR_TXCMD_RTS_FAIL_LIMIT);

	mt76_rmw(dev, MT_AGG_MRCR(band), MT_AGG_MRCR_RTS_FAIL_LIMIT |
		 MT_AGG_MRCR_TXCMD_RTS_FAIL_LIMIT,
		 FIELD_PREP(MT_AGG_MRCR_RTS_FAIL_LIMIT, 1) |
		 FIELD_PREP(MT_AGG_MRCR_TXCMD_RTS_FAIL_LIMIT, 1));

	mt76_wr(dev, MT_TMAC_TFCR0(band), 0);
	mt76_clear(dev, MT_TMAC_TCR0(band), MT_TMAC_TCR0_TBTT_STOP_CTRL);
	mt76_set(dev, MT_TMAC_TCR2(band), MT_TMAC_TCR2_SCH_DET_DIS);

	/* config rx filter for testmode rx */
	mt76_wr(dev, MT_WF_RFCR(band), 0xcf70a);
	mt76_wr(dev, MT_WF_RFCR1(band), 0);

	if (is_mt7916(&dev->mt76)) {
		/* enable MDP Tx block mode */
		mt76_clear(dev, MT_MDP_TOP_DBG_WDT_CTRL,
			   MT_MDP_TOP_DBG_WDT_CTRL_TDP_DIS_BLK);
		mt76_clear(dev, MT_MDP_TOP_DBG_CTRL,
			   MT_MDP_TOP_DBG_CTRL_ENQ_MODE);
	}
}

static void
mt7915_tm_init(struct mt7915_phy *phy, bool en)
{
	struct mt76_testmode_data *td = &phy->mt76->test;
	struct mt7915_dev *dev = phy->dev;
	int state;

	if (!test_bit(MT76_STATE_RUNNING, &phy->mt76->state))
		return;

	phy->sku_limit_en = !en;
	phy->sku_path_en = !en;
	mt7915_mcu_set_sku_en(phy);

	mt7915_tm_mode_ctrl(dev, en);
	mt7915_tm_reg_backup_restore(phy);
	mt7915_tm_set_trx(phy, TM_MAC_TXRX, !en);

	mt7915_mcu_add_bss_info(phy, phy->monitor_vif, en);
	state = en ? CONN_STATE_PORT_SECURE : CONN_STATE_DISCONNECT;
	mt7915_mcu_add_sta(dev, phy->monitor_vif, NULL, state, true);

	if (!en) {
		mt7915_tm_set_tam_arb(phy, en, 0);
		cancel_delayed_work_sync(&phy->ipi_work);

		/* remove all entry */
		td->aid = 0;
		mt7915_tm_set_entry(phy);
		if (td->txcmd_vif)
			mt7915_deinit_vif(phy, td->txcmd_vif);
		mt76_testmode_tear_down(phy->mt76);
	} else {
		td->flag |= MT_TM_FW_RX_COUNT;
		INIT_DELAYED_WORK(&phy->ipi_work, mt7915_tm_ipi_work);
	}
}

static void
mt7915_tm_update_channel(struct mt7915_phy *phy)
{
	mutex_unlock(&phy->dev->mt76.mutex);
	mt76_update_channel(phy->mt76);
	mutex_lock(&phy->dev->mt76.mutex);
}

static int
mt7915_tm_set_ba(struct mt7915_phy *phy)
{
	struct mt76_testmode_data *td = &phy->mt76->test;
	struct ieee80211_vif *vif = phy->monitor_vif;
	struct mt7915_vif *mvif = (struct mt7915_vif *)vif->drv_priv;
	struct ieee80211_ampdu_params params = { .buf_size = 256 };
	struct mt7915_dev *dev = phy->dev;
	struct mt76_wcid *wcid;

	list_for_each_entry(wcid, &td->tm_entry_list, list) {
		int tid, ret;

		params.sta = wcid_to_sta(wcid);
		for (tid = 0; tid < 8; tid++) {
			params.tid = tid;
			ret = mt7915_mcu_add_tx_ba(phy->dev, &params, true);
			if (ret)
				return ret;
		}
	}

	mt76_wr(dev, MT_AGG_AALCR0(mvif->mt76.band_idx, mvif->mt76.wmm_idx),
		0x01010101);

	return 0;
}

static int
mt7915_tm_set_muru_cfg(struct mt7915_phy *phy, struct mt7915_tm_muru *muru)
{
	struct mt7915_dev *dev = phy->dev;
	struct {
		__le32 cmd;
		struct mt7915_tm_muru muru;
	} __packed req = {
		.cmd = cpu_to_le32(MURU_SET_MANUAL_CFG),
	};

	memcpy(&req.muru, muru, sizeof(struct mt7915_tm_muru));

	return mt76_mcu_send_msg(&dev->mt76, MCU_EXT_CMD(MURU_CTRL), &req,
				 sizeof(req), false);
}

static int
mt7915_tm_set_muru_dl(struct mt7915_phy *phy)
{
	struct cfg80211_chan_def *chandef = &phy->mt76->chandef;
	struct mt76_testmode_data *td = &phy->mt76->test;
	struct ieee80211_vif *vif = phy->monitor_vif;
	struct mt7915_vif *mvif = (struct mt7915_vif *)vif->drv_priv;
	struct mt76_testmode_entry_data *ed;
	struct mt7915_tm_muru muru = {};
	struct mt7915_tm_muru_comm *comm;
	struct mt7915_tm_muru_dl *dl;
	struct mt76_wcid *wcid;
	int i;

	comm = &muru.comm;
	comm->ppdu_format = MURU_PPDU_HE_MU;
	comm->band = mvif->mt76.band_idx;
	comm->wmm_idx = mvif->mt76.wmm_idx;
	comm->spe_idx = td->tx_spe_idx;

	dl = &muru.dl;
	dl->bw = mt76_connac_tm_bw(chandef->width);
	dl->gi = td->tx_rate_sgi;
	dl->ltf = td->tx_ltf;
	dl->tx_mode = MT_PHY_TYPE_HE_MU;

	for (i = 0; i < sizeof(dl->ru); i++)
		dl->ru[i] = 0x71;

	mt76_tm_for_each_entry(phy->mt76, wcid, ed) {
		struct mt7915_tm_muru_dl_usr *dl_usr = &dl->usr[dl->user_num];

		dl_usr->wlan_idx = cpu_to_le16(wcid->idx);
		dl_usr->ru_alloc_seg = ed->aid < 8 ? 0 : 1;
		dl_usr->ru_idx = ed->ru_idx;
		dl_usr->mcs = ed->tx_rate_idx;
		dl_usr->nss = ed->tx_rate_nss - 1;
		dl_usr->ldpc = ed->tx_rate_ldpc;
		dl->ru[dl->user_num] = ed->ru_alloc;

		dl->user_num++;
	}

	muru.cfg_comm = cpu_to_le32(MURU_COMM_SET_TM);
	muru.cfg_dl = cpu_to_le32(MURU_DL_SET);

	return mt7915_tm_set_muru_cfg(phy, &muru);
}

static int
mt7915_tm_set_muru_pkt_cnt(struct mt7915_phy *phy, bool enable)
{
#define MURU_SET_TX_PKT_CNT	105
#define MURU_SET_TX_EN		106
	struct mt76_testmode_data *td = &phy->mt76->test;
	struct mt7915_dev *dev = phy->dev;
	struct {
		__le32 cmd;
		u8 band;
		u8 enable;
		u8 _rsv[2];
		__le32 tx_count;
	} __packed req = {
		.band = phy->mt76->band_idx,
		.enable = enable,
		.tx_count = enable ? cpu_to_le32(td->tx_count) : 0,
	};
	int ret;

	req.cmd = enable ? cpu_to_le32(MURU_SET_TX_PKT_CNT) :
			   cpu_to_le32(MURU_SET_TX_EN);

	ret = mt76_mcu_send_msg(&dev->mt76, MCU_EXT_CMD(MURU_CTRL), &req,
				sizeof(req), false);
	if (ret)
		return ret;

	req.cmd = enable ? cpu_to_le32(MURU_SET_TX_EN) :
			   cpu_to_le32(MURU_SET_TX_PKT_CNT);

	return mt76_mcu_send_msg(&dev->mt76, MCU_EXT_CMD(MURU_CTRL), &req,
				 sizeof(req), false);
}


static void
mt7915_tm_tx_frames_mu(struct mt7915_phy *phy, bool enable)
{
	struct mt76_testmode_data *td = &phy->mt76->test;

	if (enable) {
		struct mt7915_dev *dev = phy->dev;

		mt7915_tm_set_ba(phy);
		mt7915_tm_set_muru_dl(phy);
		mt76_rr(dev, MT_MIB_DR8(phy != &dev->phy));
	} else {
		/* set to zero for counting real tx free num */
		td->tx_done = 0;
	}

	mt7915_tm_set_muru_pkt_cnt(phy, enable);
	usleep_range(100000, 200000);
}

static bool
mt7915_tm_check_skb(struct mt7915_phy *phy)
{
	struct mt76_testmode_entry_data *ed;
	struct mt76_wcid *wcid;

	mt76_tm_for_each_entry(phy->mt76, wcid, ed) {
		struct ieee80211_tx_info *info;

		if (!ed->tx_skb)
			return false;

		info = IEEE80211_SKB_CB(ed->tx_skb);
		info->control.vif = phy->monitor_vif;
	}

	return true;
}

static void
mt7915_tm_set_tx_frames(struct mt7915_phy *phy, bool en)
{
	struct mt76_testmode_data *td = &phy->mt76->test;
	bool mu = td->tx_rate_mode == MT76_TM_TX_MODE_HE_MU;
	u32 tx_time = td->tx_time, ipg = td->tx_ipg;
	u8 duty_cycle = td->tx_duty_cycle;
	int ret;

	if (!en) {
		mt7915_tm_clean_hwq(phy);
		goto tx;
	}

	/* it is necessary to disable MAC TRX before starting TX */
	mt7915_tm_set_trx(phy, TM_MAC_RX_RXV, false);
	mt7915_tm_set_trx(phy, TM_MAC_TX, false);

	if (!mt76_testmode_param_present(td, MT76_TM_ATTR_TX_SPE_IDX))
		td->tx_spe_idx = mt76_connac_spe_idx(td->tx_antenna_mask);

	/* if all three params are set, duty_cycle will be ignored */
	if (duty_cycle && tx_time && !ipg) {
		ipg = tx_time * 100 / duty_cycle - tx_time;
	} else if (duty_cycle && !tx_time && ipg) {
		if (duty_cycle < 100)
			tx_time = duty_cycle * ipg / (100 - duty_cycle);
	}
	ret = mt7915_tm_set_ipg_params(phy, ipg, false);
	if (ret)
		goto fail;

	ret = mt7915_tm_set_tx_len(phy, tx_time);
	if (ret)
		goto fail;

	/* limit in-flight packets to half of the timeout window to avoid timeouts */
	if (ipg)
		td->tx_queued_limit = MT76_TM_TIMEOUT * USEC_PER_SEC / ipg / 2;

	if (!mt7915_tm_check_skb(phy))
		goto fail;

tx:
	mt7915_tm_set_trx(phy, TM_MAC_RX_RXV, en);
	mt7915_tm_set_trx(phy, TM_MAC_TX, en);
	mt7915_tm_set_tam_arb(phy, en, mu);
	if (mu)
		mt7915_tm_tx_frames_mu(phy, en);

	return;

fail:
	mt76_tm_dbg(&phy->dev->mt76, "Failed to start TX");
}

static int
mt7915_tm_get_rx_stats(struct mt7915_phy *phy, bool clear)
{
#define CMD_RX_STAT_BAND	0x3
	struct mt7915_tm_rx_stat_band *rs_band;
	struct mt7915_dev *dev = phy->dev;
	struct sk_buff *skb;
	struct {
		u8 format_id;
		u8 band;
		u8 _rsv[2];
	} __packed req = {
		.format_id = CMD_RX_STAT_BAND,
		.band = phy->mt76->band_idx,
	};
	int ret;

	ret = mt76_mcu_send_and_get_msg(&dev->mt76, MCU_EXT_CMD(RX_STAT),
					&req, sizeof(req), true, &skb);
	if (ret)
		return ret;

	rs_band = (struct mt7915_tm_rx_stat_band *)skb->data;

	if (!clear) {
		enum mt76_rxq_id q = req.band ? MT_RXQ_BAND1 : MT_RXQ_MAIN;
		struct mt76_testmode_data *td = &phy->mt76->test;

		td->rx_stats[q].packets += le32_to_cpu(rs_band->mdrdy_cnt);
		td->rx_stats[q].rx_success += le16_to_cpu(rs_band->fcs_succ);
		td->rx_stats[q].fcs_error += le16_to_cpu(rs_band->fcs_err);
		td->rx_stats[q].len_mismatch += le16_to_cpu(rs_band->len_mismatch);
	}

	dev_kfree_skb(skb);

	return 0;
}

static void
mt7915_tm_reset_rx_stats(struct mt76_phy *mphy)
{
	struct mt76_testmode_data *td = &mphy->test;
	struct mt7915_phy *phy = mphy->priv;
	int ret;

	ret = mt76_testmode_alloc_last_rx(mphy, hweight16(mt7915_band_chainmask(phy)));
	if (!ret) {
		memset(td->last_rx.rcpi, 0, td->last_rx.path);
		memset(td->last_rx.rssi, 0, td->last_rx.path);
		memset(td->last_rx.ib_rssi, 0, td->last_rx.path);
		memset(td->last_rx.wb_rssi, 0, td->last_rx.path);
	}
	td->last_rx.freq_offset = 0;
	td->last_rx.snr = 0;

	mt7915_tm_get_rx_stats(phy, true);
	memset(&td->rx_stats, 0, sizeof(td->rx_stats));

	/* clear fw count */
	mt7915_tm_set_phy_count(phy, 0);
	mt7915_tm_set_phy_count(phy, 1);
}

static int
mt7915_tm_set_rx_user_idx(struct mt7915_phy *phy, u8 aid)
{
	struct mt76_testmode_entry_data *ed;
	struct mt7915_dev *dev = phy->dev;
	struct mt76_wcid *wcid = NULL;
	struct {
		u8 band;
		u8 _rsv;
		__le16 wlan_idx;
	} __packed req = {
		.band = phy->mt76->band_idx,
	};

	mt76_tm_for_each_entry(phy->mt76, wcid, ed)
		if (ed->aid == aid)
			break;

	if (list_entry_is_head(wcid, &phy->mt76->test.tm_entry_list, list))
		return -EINVAL;

	req.wlan_idx = cpu_to_le16(wcid->idx);

	return mt76_mcu_send_msg(&dev->mt76, MCU_EXT_CMD(RX_STAT_USER_CTRL),
				 &req, sizeof(req), false);
}

static int
mt7915_tm_set_muru_aid(struct mt7915_phy *phy, u16 aid)
{
	struct mt7915_dev *dev = phy->dev;
	struct mt7915_tm_cmd req = {
		.testmode_en = 1,
		.param_idx = MCU_ATE_SET_MU_RX_AID,
		.param.rx_aid.band = cpu_to_le32(phy->mt76->band_idx),
		.param.rx_aid.aid = cpu_to_le16(aid),
	};

	return mt76_mcu_send_msg(&dev->mt76, MCU_EXT_CMD(ATE_CTRL), &req,
				 sizeof(req), false);
}

static void
mt7915_tm_set_rx_frames(struct mt7915_phy *phy, bool en)
{
	struct mt76_testmode_data *td = &phy->mt76->test;

	mt7915_tm_set_trx(phy, TM_MAC_RX_RXV, en);
	if (!en) {
		mt7915_tm_set_trx(phy, TM_MAC_TX, false);
		if (td->tx_rate_mode == MT76_TM_TX_MODE_HE_MU)
			mt7915_tm_set_muru_aid(phy, 0xf800);
		return;
	}

	if (td->bf_en)
		mt7915_tm_set_trx(phy, TM_MAC_TX, true);

	if (td->aid)
		mt7915_tm_set_rx_user_idx(phy, td->aid);

	if (td->tx_rate_mode == MT76_TM_TX_MODE_HE_MU)
		mt7915_tm_set_muru_aid(phy, td->mu_aid);
}

static int
mt7915_tm_rf_switch_mode(struct mt7915_dev *dev, u32 oper)
{
	struct mt7915_tm_rf_test req = {
		.op.op_mode = cpu_to_le32(oper),
	};

	return mt76_mcu_send_msg(&dev->mt76, MCU_EXT_CMD(RF_TEST), &req,
				 sizeof(req), true);
}

static int
mt7915_tm_set_tx_cont(struct mt7915_phy *phy, bool en)
{
#define CONT_WAVE_MODE_OFDM	3
	struct cfg80211_chan_def *chandef = &phy->mt76->chandef;
	struct mt76_testmode_data *td = &phy->mt76->test;
	struct mt7915_dev *dev = phy->dev;
	struct mt7915_tm_rf_test req = {
		.action = RF_ACT_IN_RFTEST,
		.icap_len = RF_TEST_ICAP_LEN,
		.op.rf.func_idx = cpu_to_le32(RF_TEST_TX_CONT_START),
	};
	struct tm_tx_cont *tx_cont = &req.op.rf.param.tx_cont;
	u8 mode, rate_idx = td->tx_rate_idx;
	u8 band = phy->mt76->band_idx;
	u16 rateval;
	int ret;

	tx_cont->control_ch = chandef->chan->hw_value;
	tx_cont->center_ch = ieee80211_frequency_to_channel(chandef->center_freq1);
	tx_cont->tx_ant = td->tx_antenna_mask;
	tx_cont->band = band;
	tx_cont->txfd_mode = CONT_WAVE_MODE_OFDM;
	tx_cont->bw = mt76_connac_tm_bw(chandef->width);

	if (!en) {
		req.op.rf.param.func_data = cpu_to_le32(band);
		req.op.rf.func_idx = cpu_to_le32(RF_TEST_TX_CONT_STOP);
		ret = mt76_mcu_send_msg(&dev->mt76, MCU_EXT_CMD(RF_TEST), &req,
					sizeof(req), true);
		if (ret)
			return ret;

		return mt7915_tm_rf_switch_mode(dev, RF_OPER_NORMAL);
	}

	if (td->tx_rate_mode <= MT76_TM_TX_MODE_OFDM) {
		struct ieee80211_supported_band *sband;
		u8 idx = rate_idx;

		if (chandef->chan->band == NL80211_BAND_5GHZ)
			sband = &phy->mt76->sband_5g.sband;
		else if (chandef->chan->band == NL80211_BAND_6GHZ)
			sband = &phy->mt76->sband_6g.sband;
		else
			sband = &phy->mt76->sband_2g.sband;

		if (td->tx_rate_mode == MT76_TM_TX_MODE_OFDM &&
		    chandef->chan->band == NL80211_BAND_2GHZ)
			idx += 4;

		if (idx >= sband->n_bitrates)
			return -EINVAL;

		rate_idx = sband->bitrates[idx].hw_value & 0xff;
	}

	mode = mt76_connac_tm_phy_mode(td->tx_rate_mode);

	rateval =  mode << 6 | rate_idx;
	tx_cont->rateval = cpu_to_le16(rateval);

	ret = mt7915_tm_rf_switch_mode(dev, RF_OPER_RF_TEST);
	if (ret)
		return ret;

	mt7915_tm_update_channel(phy);

	return mt76_mcu_send_msg(&dev->mt76, MCU_EXT_CMD(RF_TEST), &req,
				 sizeof(req), true);
}

static int
mt7915_tm_group_precal(struct mt7915_phy *phy, enum mt76_testmode_state state)
{
	struct mt7915_dev *dev = phy->dev;
	struct mt76_dev *mdev = &dev->mt76;
	struct mt7915_tm_rf_test req = {
		.action = RF_ACT_IN_RFTEST,
		.icap_len = 8,
		.op.rf.func_idx = cpu_to_le32(RF_TEST_RE_CAL),
		.op.rf.param.cal_param.func_data = cpu_to_le32(RF_PRE_CAL),
	};
	u32 offs, *pre_cal;
	u8 *eeprom;
	int ret;

	if (dev->eeprom_mode != EEPROM_MODE_FLASH &&
	    dev->eeprom_mode != EEPROM_MODE_BIN) {
		dev_err(dev->mt76.dev, "Currently not in FLASH or BIN MODE,return!\n");
		return -EINVAL;
	}

	eeprom = mdev->eeprom.data;
	dev->precal.cur_offs = 0;
	offs = is_mt7915(&dev->mt76) ? MT_EE_DO_PRECAL : MT_EE_DO_PRECAL_V2;

	switch (state) {
	case MT76_TM_STATE_GROUP_PRECAL:
		ret = mt76_eeprom_precal_alloc(mdev);
		if (ret)
			return ret;

		ret = mt76_mcu_send_msg(&dev->mt76, MCU_EXT_CMD(RF_TEST), &req,
					sizeof(req), true);
		if (ret)
			return ret;

		ret = wait_event_timeout(mdev->mcu.wait,
					 dev->precal.cur_offs == dev->precal.group_size,
					 30 * HZ);
		ret = ret ? 0 : -ETIMEDOUT;
		break;
	case MT76_TM_STATE_GROUP_PRECAL_CLEAN:
		pre_cal = (u32 *)dev->mt76.cal.data;
		if (!pre_cal)
			return 0;
		memset(pre_cal, 0, dev->precal.group_size);
		eeprom[offs] &= ~MT_EE_WIFI_CAL_GROUP;
		return 0;
	default:
		return -EINVAL;
	}

	if (!ret)
		eeprom[offs] |= MT_EE_WIFI_CAL_GROUP;

	return ret;
}

static int
mt7915_tm_dpd_precal_send_req(struct mt7915_phy *phy,
			      const struct ieee80211_channel *chan_list,
			      u32 channel_size, enum nl80211_chan_width width,
			      u32 func_data)
{
	struct mt7915_dev *dev = phy->dev;
	struct mt76_phy *mphy = phy->mt76;
	struct cfg80211_chan_def chandef_backup, *chandef = &mphy->chandef;
	struct ieee80211_channel chan_backup;
	struct mt7915_tm_rf_test req = {
		.action = RF_ACT_IN_RFTEST,
		.icap_len = 8,
		.op.rf.func_idx = cpu_to_le32(RF_TEST_RE_CAL),
		.op.rf.param.cal_param.func_data = cpu_to_le32(func_data),
		.op.rf.param.cal_param.band_idx = mphy->band_idx,
	};
	int i, ret;

	if (!chan_list || !channel_size)
		return -EOPNOTSUPP;

	memcpy(&chan_backup, chandef->chan, sizeof(struct ieee80211_channel));
	memcpy(&chandef_backup, chandef, sizeof(struct cfg80211_chan_def));

	for (i = 0; i < channel_size; i++) {
		memcpy(chandef->chan, &chan_list[i], sizeof(struct ieee80211_channel));
		chandef->center_freq1 = chandef->chan->center_freq;
		chandef->width = width;

		/* set channel switch reason to bypass dpd */
		if (!is_mt7915(&dev->mt76))
			mphy->offchannel = true;
		ret = mt7915_mcu_set_chan_info(phy, MCU_EXT_CMD(CHANNEL_SWITCH));
		if (ret) {
			dev_err(dev->mt76.dev, "%s: failed to set chan info (%pe)\n",
				__func__, ERR_PTR(ret));
			goto out;
		}

		ret = mt76_mcu_send_msg(&dev->mt76, MCU_EXT_CMD(RF_TEST), &req,
					sizeof(req), true);
		if (ret) {
			dev_err(dev->mt76.dev, "%s: failed to trigger calibration (%pe)\n",
				__func__, ERR_PTR(ret));
			goto out;
		}
	}

out:
	mphy->offchannel = false;
	memcpy(chandef, &chandef_backup, sizeof(struct cfg80211_chan_def));
	memcpy(chandef->chan, &chan_backup, sizeof(struct ieee80211_channel));
	mt7915_mcu_set_chan_info(phy, MCU_EXT_CMD(CHANNEL_SWITCH));

	return ret;
}

static int
mt7915_tm_dpd_precal(struct mt7915_phy *phy, enum mt76_testmode_state state)
{
	const struct ieee80211_channel *ch_list = NULL;
	struct mt7915_dev *dev = phy->dev;
	struct mt76_dev *mdev = &dev->mt76;
	u32 wait_on_precal_offset = 0;
	u8 do_precal, *eeprom;
	u32 offs, *pre_cal;
	int ret;

	if (dev->eeprom_mode != EEPROM_MODE_FLASH &&
	    dev->eeprom_mode != EEPROM_MODE_BIN) {
		dev_err(mdev->dev, "Currently not in FLASH or BIN MODE,return!\n");
		return -EOPNOTSUPP;
	}

	if (state < MT76_TM_STATE_DPD_CLEAN) {
		ret = mt76_eeprom_precal_alloc(mdev);
		if (ret)
			return ret;
	}

	eeprom = mdev->eeprom.data;
	dev->precal.cur_offs = 0;
	offs = is_mt7915(&dev->mt76) ? MT_EE_DO_PRECAL : MT_EE_DO_PRECAL_V2;

#define dpd_precal_ch(_radio, _bw, _func_data)						\
	do {										\
		u8 __ch_num = dev->precal.ch_num_ ## _radio ## g_bw ## _bw;		\
											\
		if (!ch_list)								\
			ch_list = dpd_ ## _radio ## g_ch_list_bw ## _bw;		\
		do_precal = MT_EE_WIFI_CAL_DPD_ ## _radio ## G;				\
		ret = mt7915_tm_dpd_precal_send_req(phy, ch_list, __ch_num,		\
						    NL80211_CHAN_WIDTH_ ## _bw,		\
						    _func_data);			\
		if (ret)								\
			return ret;							\
											\
		wait_on_precal_offset += __ch_num * PRECAL(DPD_PER_CH_SIZE);		\
		ret = wait_event_timeout(mdev->mcu.wait,				\
					 dev->precal.cur_offs == wait_on_precal_offset,	\
					 30 * HZ);					\
		ret = ret ? 0 : -ETIMEDOUT;						\
		ch_list = NULL;								\
	} while (0)

	switch (state) {
	case MT76_TM_STATE_DPD_2G:
		dpd_precal_ch(2, 20, RF_DPD_FLAT_CAL);
		break;
	case MT76_TM_STATE_DPD_5G:
		if (is_mt7915(&dev->mt76)) {
			ch_list = dpd_5g_ch_list_bw20_7915;
			dpd_precal_ch(5, 20, RF_DPD_FLAT_CAL);
			break;
		}

		dpd_precal_ch(5, 20, RF_DPD_FLAT_5G_CAL);
		if (ret)
			return ret;

		dpd_precal_ch(5, 160, RF_DPD_FLAT_5G_CAL);
		break;
	case MT76_TM_STATE_DPD_6G:
		dpd_precal_ch(6, 20, RF_DPD_FLAT_6G_CAL);
		if (ret)
			return ret;

		dpd_precal_ch(6, 160, RF_DPD_FLAT_6G_CAL);
		break;
	case MT76_TM_STATE_DPD_CLEAN:
		pre_cal = (u32 *)mdev->cal.data;
		if (!pre_cal)
			return 0;
		memset(pre_cal + (dev->precal.group_size / sizeof(u32)),
		       0, dev->precal.dpd_size);
		do_precal = MT_EE_WIFI_CAL_DPD;
		eeprom[offs] &= ~do_precal;
		return 0;
	default:
		return -EINVAL;
	}

#undef dpd_precal_ch

	if (!ret)
		eeprom[offs] |= do_precal;

	return ret;
}

static void
mt7915_tm_re_cal_event(struct mt7915_dev *dev, struct mt7915_tm_rf_test_data *data, u32 len)
{
	u32 base, dpd_offset_2g, dpd_offset_5g, cal_type;
	u8 *cal = dev->mt76.cal.data;

	dpd_offset_5g = (dev->precal.ch_num_6g_bw20 + dev->precal.ch_num_6g_bw160) *
			PRECAL(DPD_PER_CH_SIZE);
	dpd_offset_2g = dpd_offset_5g +
			(dev->precal.ch_num_5g_bw20 + dev->precal.ch_num_5g_bw160) *
			PRECAL(DPD_PER_CH_SIZE);
	cal_type = le32_to_cpu(data->cal_type);

	switch (cal_type) {
	case RF_PRE_CAL:
		base = 0;
		break;
	case RF_DPD_FLAT_CAL:
		base = dev->precal.group_size + dpd_offset_2g;
		break;
	case RF_DPD_FLAT_5G_CAL:
		base = dev->precal.group_size + dpd_offset_5g;
		break;
	case RF_DPD_FLAT_6G_CAL:
		base = dev->precal.group_size;
		break;
	default:
		dev_err(dev->mt76.dev, "%s: unknown calibration type %x\n",
			__func__, cal_type);
		return;
	}

	if (base + dev->precal.cur_offs + len > dev->mt76.cal.size) {
		dev_err(dev->mt76.dev, "%s: length out of bound %d\n",
			__func__, len);
		return;
	}

	cal += (base + dev->precal.cur_offs);

	memcpy(cal, data->data, len);
	dev->precal.cur_offs += len;
	wake_up(&dev->mt76.mcu.wait);
}

void mt7915_tm_rf_test_event(struct mt7915_dev *dev, struct sk_buff *skb)
{
	struct mt7915_tm_rf_test_result *result;
	struct mt7915_tm_rf_test_data *data;
	u32 event_type, len;

	result = (struct mt7915_tm_rf_test_result *)skb->data;
	data = (struct mt7915_tm_rf_test_data *)result->event;

	event_type = le32_to_cpu(result->func_idx);
	len = le32_to_cpu(result->payload_len) - sizeof(struct mt7915_tm_rf_test_data);

	switch (event_type) {
	case RF_TEST_RE_CAL:
		mt7915_tm_re_cal_event(dev, data, len);
		break;
	default:
		break;
	}
}

static int
mt7915_tm_set_offchan(struct mt7915_phy *phy)
{
	struct mt76_phy *mphy = phy->mt76;
	struct mt76_testmode_data *td = &mphy->test;
	struct mt7915_dev *dev = phy->dev;
	struct cfg80211_chan_def chandef = {};
	int ret = -EINVAL, freq;
	char reason[20];

	if (!mphy->cap.has_5ghz) {
		strscpy(reason, "band", sizeof(reason));
		goto out;
	}

	freq = ieee80211_channel_to_frequency(td->offchan_ch, NL80211_BAND_5GHZ);

	/* disable RDD */
	if (!freq) {
		ret = mt7915_mcu_rdd_background_enable(phy, NULL);
		if (ret)
			strscpy(reason, "background disable", sizeof(reason));
		goto out;
	}

	chandef.chan = ieee80211_get_channel(mphy->hw->wiphy, freq);
	if (!chandef.chan) {
		strscpy(reason, "control channel", sizeof(reason));
		goto out;
	}

	if (!mt76_testmode_param_present(td, MT76_TM_ATTR_OFF_CH_SCAN_BW))
		td->offchan_bw = NL80211_CHAN_WIDTH_20;
	chandef.width = td->offchan_bw;

	if (!mt76_testmode_param_present(td, MT76_TM_ATTR_OFF_CH_SCAN_CENTER_CH))
		td->offchan_center_ch = mt76_testmode_get_offchan_center(&chandef);
	chandef.center_freq1 = ieee80211_channel_to_frequency(td->offchan_center_ch,
							      NL80211_BAND_5GHZ);
	if (!cfg80211_chandef_valid(&chandef)) {
		strscpy(reason, "chandef", sizeof(reason));
		goto out;
	}

	memset(&dev->rdd2_chandef, 0, sizeof(struct cfg80211_chan_def));

	ret = mt7915_mcu_rdd_background_enable(phy, &chandef);
	if (ret) {
		strscpy(reason, "background enable", sizeof(reason));
		goto out;
	}

	dev->rdd2_phy = phy;
	dev->rdd2_chandef = chandef;

	return 0;

out:
	if (ret)
		dev_err(dev->mt76.dev, "%s: failed to set offchan (invalid %s), ret=%d\n",
			__func__, reason, ret);

	td->offchan_ch = 0;
	td->offchan_center_ch = 0;
	td->offchan_bw = 0;

	return ret;
}

static void
mt7915_tm_dump_ipi(struct mt7915_phy *phy, struct mt7915_tm_rdd_ipi_data *data)
{
#define PRECISION	100
	struct mt76_testmode_data *td = &phy->mt76->test;
	struct mt7915_dev *dev = phy->dev;
	static const char * const power_bound[] = {
		[RDD_IPI_HIST_0] = "-92",
		[RDD_IPI_HIST_1] = "-89",
		[RDD_IPI_HIST_2] = "-86",
		[RDD_IPI_HIST_3] = "-83",
		[RDD_IPI_HIST_4] = "-80",
		[RDD_IPI_HIST_5] = "-75",
		[RDD_IPI_HIST_6] = "-70",
		[RDD_IPI_HIST_7] = "-65",
		[RDD_IPI_HIST_8] = "-60",
		[RDD_IPI_HIST_9] = "-55",
		[RDD_IPI_HIST_10] = "inf",
	};
	__le32 *ipi_hist_data;
	u32 tx_assert_time;
	u8 i, antenna_idx;

	if (data->is_ctrl) {
		tx_assert_time = le32_to_cpu(data->ctrl.tx_assert_time);
		ipi_hist_data = data->ctrl.ipi_hist_val;
	} else {
		tx_assert_time = le32_to_cpu(data->scan.tx_assert_time);
	}

	for (i = 0, antenna_idx = data->start_antenna; i < data->antenna_num; i++, antenna_idx++) {
		u32 percent, self_idle_ratio, ipi_idle_ratio, channel_load = 0;
		u32 free_count = 0;
		u32 count_th = 0;
		u8 ipi_idx;

		if (!data->is_ctrl)
			ipi_hist_data = data->scan.ipi_hist_val[antenna_idx];

		dev_info(dev->mt76.dev, "Antenna index: %d\n", antenna_idx);
		for (ipi_idx = 0; ipi_idx < POWER_INDICATE_HIST_MAX; ipi_idx++) {
			u32 count = le32_to_cpu(ipi_hist_data[ipi_idx]);

			dev_info(dev->mt76.dev,
				 "IPI %d (power range: (%s, %s] dBm): ipi count = %d\n",
				 ipi_idx, ipi_idx ? power_bound[ipi_idx - 1] : "-inf",
				 power_bound[ipi_idx], count);

			if (td->ipi_threshold <= ipi_idx && ipi_idx <= RDD_IPI_HIST_10)
				count_th += count;

			free_count += count;
		}

		dev_info(dev->mt76.dev,
			 "IPI threshold %d: count threshold = %d, free count = %d\n",
			 td->ipi_threshold, count_th, free_count);
		dev_info(dev->mt76.dev, "TX assert time =  %d [ms]\n",
			 tx_assert_time / 1000);

		/* Calculate channel load = (self idle ratio - idle ratio) / self idle ratio */
		percent = free_count ? div_u64((u64)count_th * 100 * PRECISION, free_count) : 0;
		ipi_idle_ratio = ((100 * PRECISION) - percent) / PRECISION;
		self_idle_ratio = PRECISION * 100 *
				  (td->ipi_period - (tx_assert_time / 1000)) /
				  td->ipi_period / PRECISION;

		if (self_idle_ratio <= td->ipi_threshold) {
			dev_info(dev->mt76.dev,
				 "band[%d]: self idle ratio = %d%%, idle ratio = %d%%\n",
				 phy->mt76->band_idx, self_idle_ratio, ipi_idle_ratio);
			return;
		}

		if (self_idle_ratio >= ipi_idle_ratio)
			channel_load = self_idle_ratio - ipi_idle_ratio;

		channel_load = (100 * channel_load) / self_idle_ratio;
		dev_info(dev->mt76.dev,
			 "band[%d]: chan load = %d%%, self idle ratio = %d%%, idle ratio = %d%%\n",
			 phy->mt76->band_idx, channel_load, self_idle_ratio, ipi_idle_ratio);
	}
}

static int
mt7915_tm_ipi_hist_ctrl(struct mt7915_phy *phy, struct mt7915_tm_rdd_ipi_data *data,
			u8 cmd, bool wait_resp)
{
	struct mt7915_dev *dev = phy->dev;
	struct {
		u8 ipi_hist_idx;
		u8 band_idx;
		u8 set_val;
		u8 rsv;
		__le32 idle_power_th;
		__le32 idle_power_max_cnt;
		__le32 idle_power_duration;
		__le32 idle_power_cmd_type;
	} __packed req = {
		.ipi_hist_idx = cmd,
		.band_idx = phy->mt76->band_idx,
	};
	struct sk_buff *skb;
	int ret;

	if (!wait_resp)
		return mt76_mcu_send_msg(&dev->mt76, MCU_EXT_CMD(IPI_HIST_CTRL),
					 &req, sizeof(req), true);

	ret = mt76_mcu_send_and_get_msg(&dev->mt76, MCU_EXT_QUERY(IPI_HIST_CTRL),
					&req, sizeof(req), wait_resp, &skb);
	if (ret)
		return ret;

	memcpy(&data->ctrl, skb->data, sizeof(struct mt7915_tm_rdd_ipi_ctrl));
	data->is_ctrl = true;
	dev_kfree_skb(skb);

	return 0;
}

static int
mt7915_tm_ipi_hist_scan(struct mt7915_phy *phy, struct mt7915_tm_rdd_ipi_data *data,
			u8 mode, bool wait_resp)
{
	struct mt7915_dev *dev = phy->dev;
	struct rdd_ipi_hist_scan {
		u8 mode;
		u8 pd_setting;
		u8 band_idx;
		u8 rsv;
	} __packed req = {
		.mode = mode,	/*TODO: check is 0 or 1*/
		.pd_setting = 1,
		.band_idx = phy->mt76->band_idx,
	};
	struct sk_buff *skb;
	int ret;

	ret = mt76_mcu_send_and_get_msg(&dev->mt76, MCU_EXT_CMD(IPI_HIST_SCAN),
					&req, sizeof(req), wait_resp, &skb);
	if (ret)
		return ret;

	if (!wait_resp)
		return 0;

	memcpy(&data->scan, skb->data, sizeof(struct mt7915_tm_rdd_ipi_scan));
	dev_kfree_skb(skb);

	return 0;
}

static void
mt7915_tm_ipi_work(struct work_struct *work)
{
	struct mt7915_phy *phy = container_of(work, struct mt7915_phy, ipi_work.work);
	struct mt76_testmode_data *td = &phy->mt76->test;
	struct mt7915_tm_rdd_ipi_data data = {};
	struct mt7915_dev *dev = phy->dev;

	data.antenna_num = 1;
	if (!is_mt7915(&dev->mt76)) {
		if (phy->mt76->band_idx)
			data.start_antenna = 4;

		/* Use all antenna */
		if (td->ipi_antenna_idx == MT76_TM_IPI_ANTENNA_ALL)
			data.antenna_num = 4;
		else
			data.start_antenna += td->ipi_antenna_idx;

		mt7915_tm_ipi_hist_scan(phy, &data, 0, true);
	} else {
		data.start_antenna = 4;
		mt7915_tm_ipi_hist_ctrl(phy, &data, RDD_IPI_HIST_ALL_CNT, true);
	}

	mt7915_tm_dump_ipi(phy, &data);
}

static void
mt7915_tm_reset_ipi(struct mt7915_phy *phy)
{
#define IPI_RESET_BIT	BIT(2)
	struct mt7915_dev *dev = phy->dev;

	if (is_mt7915(&dev->mt76))
		mt7915_tm_ipi_hist_ctrl(phy, NULL, RDD_SET_IPI_HIST_RESET, false);
	else
		mt76_set(dev, MT_WF_IPI_RESET, IPI_RESET_BIT);
}

static int
mt7915_tm_set_ipi(struct mt7915_phy *phy)
{
	struct mt76_testmode_data *td = &phy->mt76->test;

	mt7915_tm_reset_ipi(phy);

	cancel_delayed_work(&phy->ipi_work);
	ieee80211_queue_delayed_work(phy->mt76->hw, &phy->ipi_work,
				     msecs_to_jiffies(td->ipi_period));

	return 0;
}

static int
mt7915_tm_txbf_alloc_txcmd_vif(struct mt7915_phy *phy)
{
	struct mt76_testmode_data *td = &phy->mt76->test;
	struct mt7915_dev *dev = phy->dev;
	int ret;

	if (td->txcmd_vif)
		return 0;

	td->txcmd_vif = devm_kzalloc(dev->mt76.dev,
				     sizeof(*td->txcmd_vif) + sizeof(struct mt7915_vif),
				     GFP_KERNEL);
	if (!td->txcmd_vif)
		return -ENOMEM;

	memcpy(td->txcmd_vif, phy->monitor_vif, sizeof(*td->txcmd_vif));
	ret = mt7915_init_vif(phy, td->txcmd_vif, td->bf_en);
	if (ret) {
		devm_kfree(dev->mt76.dev, td->txcmd_vif);
		td->txcmd_vif = NULL;

		return ret;
	}

	return 0;
}

static int
mt7915_tm_txbf_init(struct mt7915_phy *phy, u16 *val)
{
#define EBF_BBP_RX_OFFSET	0x10280
#define EBF_BBP_RX_ENABLE	(BIT(0) | BIT(15))
#define WF1			1
#define WF2			2
	struct mt76_testmode_data *td = &phy->mt76->test;
	void *phase_cal, *pfmu_data, *pfmu_tag;
	struct mt7915_dev *dev = phy->dev;
	u8 addr, peer_addr, bss_addr;
	bool enable = val[0];
	int ret = 0;

	if (!enable)
		goto out;

	if (!dev->mt76.txbf_phase_cal) {
		phase_cal = devm_kzalloc(dev->mt76.dev,
					 sizeof(struct mt7915_txbf_phase) *
					 MAX_PHASE_GROUP_NUM,
					 GFP_KERNEL);
		if (!phase_cal)
			return -ENOMEM;

		dev->mt76.txbf_phase_cal = phase_cal;
	}

	if (!td->txbf.pfmu_data) {
		pfmu_data = devm_kzalloc(dev->mt76.dev,
					 sizeof(struct mt7915_pfmu_data) *
					 MT7915_TXBF_SUBCAR_NUM,
					 GFP_KERNEL);
		if (!pfmu_data)
			return -ENOMEM;

		td->txbf.pfmu_data = pfmu_data;
	}

	if (!td->txbf.pfmu_tag) {
		pfmu_tag = devm_kzalloc(dev->mt76.dev,
					sizeof(struct mt7915_pfmu_tag), GFP_KERNEL);
		if (!pfmu_tag)
			return -ENOMEM;

		td->txbf.pfmu_tag = pfmu_tag;
	}

	td->bf_en = 1;

	/* 00:11:11:11:11:11 for golden/instrument (own mac addr)
	 * 00:22:22:22:22:22 for DUT (own mac addr)
	 * 00:22:22:22:22:22 for bssid
	 */
	bss_addr = TXBF_DUT_MAC_SUBADDR;
	if (td->is_txbf_dut) {
		addr = TXBF_DUT_MAC_SUBADDR;
		peer_addr = TXBF_GOLDEN_MAC_SUBADDR;
	} else {
		addr = TXBF_GOLDEN_MAC_SUBADDR;
		peer_addr = TXBF_DUT_MAC_SUBADDR;
	}
	memset(td->addr, 0, sizeof(td->addr));
	memset(td->addr[0] + 1, peer_addr, ETH_ALEN - 1);
	memset(td->addr[1] + 1, addr, ETH_ALEN - 1);
	memset(td->addr[2] + 1, bss_addr, ETH_ALEN - 1);
	memcpy(phy->monitor_vif->addr, td->addr[1], ETH_ALEN);
	ret = mt7915_mcu_add_dev_info(phy, phy->monitor_vif, true);
	if (ret)
		goto out;

	/* Add second interface in wtbl for using TXCMD to transmit sounding */
	ret = mt7915_tm_txbf_alloc_txcmd_vif(phy);
	if (ret)
		goto out;

	if (td->ebf && !td->is_txbf_dut) {
		u8 is_160hz = val[1];

		/* Turn On BBP CR for RX */
		mt76_set(dev, EBF_BBP_RX_OFFSET, EBF_BBP_RX_ENABLE);
		dev_info(dev->mt76.dev, "Set BBP RX CR = %x\n", mt76_rr(dev, EBF_BBP_RX_OFFSET));

		/* Set TX antenna mask of golden: default use WF0 only */
		td->tx_antenna_mask = 1;
		if (is_mt7915(&dev->mt76)) {
			/* Add WF1/WF2 for dbdc/single band in BW 160 */
			td->tx_antenna_mask |= is_160hz << (dev->dbdc_support ? WF1 : WF2);
			/* Shift to WF2/WF3 for dbdc band 1 */
			td->tx_antenna_mask <<= 2 * phy->mt76->band_idx;
		}
	} else if (td->ebf && td->is_txbf_dut) {
		/* Enable ETxBF Capability */
		dev->ibf = false;
		ret = mt7915_mcu_set_txbf(dev, BF_TYPE_UPDATE);
		if (ret)
			goto out;

		/* Set TX antenna mask of DUT */
		td->tx_antenna_mask = mt7915_band_chainmask(phy);
		td->tx_spe_idx = phy->mt76->band_idx ? 25 : 24;
		/* Shift to WF2/WF3 for dbdc band 1, Nss = 2 */
		if ((hweight8(td->tx_antenna_mask) == 2) && phy->mt76->band_idx)
			td->tx_antenna_mask <<= 2;
	} else {
		if (td->is_txbf_dut) {
			int nss;

			/* Enable ITxBF Capability */
			dev->ibf = true;
			ret = mt7915_mcu_set_txbf(dev, BF_TYPE_UPDATE);
			if (ret)
				goto out;

			td->tx_antenna_mask = mt7915_band_chainmask(phy);
			nss = hweight8(td->tx_antenna_mask);
			if (nss > 1 && nss <= 4)
				td->tx_rate_idx = 15 + 8 * (nss - 2);
			else
				td->tx_rate_idx = 31;
		} else {
			td->tx_antenna_mask  = 1;
			mt76_set(dev, EBF_BBP_RX_OFFSET, EBF_BBP_RX_ENABLE);
			dev_info(dev->mt76.dev, "Set BBP RX CR = %x\n",
				 mt76_rr(dev, EBF_BBP_RX_OFFSET));
		}
		td->tx_rate_mode = MT76_TM_TX_MODE_HT;
		td->tx_length = 1024;
		td->tx_rate_sgi = 0;
		td->tx_ipg = 100;
	}

	ret = mt7915_mcu_add_bss_info(phy, phy->monitor_vif, true);
	if (ret)
		goto out;

	ret = mt7915_tm_set_trx(phy, TM_MAC_TX, true);
	if (ret)
		goto out;

	return 0;

out:
	td->bf_en = 0;
	return ret;
}

static int
mt7915_tm_txbf_phase_comp(struct mt7915_phy *phy, u16 *val)
{
	struct mt7915_dev *dev = phy->dev;
	struct {
		u8 category;
		u8 wlan_idx_lo;
		u8 bw;
		u8 jp_band;
		u8 dbdc_idx;
		bool read_from_e2p;
		bool disable;
		u8 wlan_idx_hi;
		u8 buf[40];
	} __packed req = {
		.category = BF_IBF_PHASE_COMP,
		.bw = val[0],
		.jp_band = (val[2] == 1) ? 1 : 0,
		.dbdc_idx = phy->mt76->band_idx,
		.read_from_e2p = val[3],
		.disable = val[4],
	};
	struct mt7915_txbf_phase *phase = (struct mt7915_txbf_phase *)dev->mt76.txbf_phase_cal;
	u8 group = val[2];

	if (!phase || group >= MAX_PHASE_GROUP_NUM)
		return -EINVAL;

	wait_event_timeout(dev->mt76.tx_wait, phase[group].status != 0, HZ);
	memcpy(req.buf, &phase[group].phase, sizeof(req.buf));

	mt76_tm_dbg(&dev->mt76, "phase comp info");
	print_hex_dump(KERN_INFO, "", DUMP_PREFIX_NONE, 16, 1,
		       &req, sizeof(req), 0);

	return mt76_mcu_send_msg(&dev->mt76, MCU_EXT_CMD(TXBF_ACTION), &req,
				 sizeof(req), true);
}

static int
mt7915_tm_txbf_profile_tag_write(struct mt7915_phy *phy, u8 pfmu_idx,
				 struct mt7915_pfmu_tag *tag)
{
	struct mt7915_dev *dev = phy->dev;
	struct {
		u8 format_id;
		u8 pfmu_idx;
		bool bfer;
		u8 dbdc_idx;
		u8 buf[64];
	} __packed req = {
		.format_id = BF_PFMU_TAG_WRITE,
		.pfmu_idx = pfmu_idx,
		.bfer = 1,
		.dbdc_idx = phy != &dev->phy,
	};

	memcpy(req.buf, tag, sizeof(*tag));
	wait_event_timeout(dev->mt76.tx_wait,
			   le32_get_bits(tag->t1.dw[0], PFMU_T1_DW0_PFMU_IDX), HZ);

	return mt76_mcu_send_msg(&dev->mt76, MCU_EXT_CMD(TXBF_ACTION), &req,
				 sizeof(req), false);
}

static int
mt7915_tm_txbf_apply_tx(struct mt7915_phy *phy, u16 wlan_idx, bool ebf,
			bool ibf, bool phase_cal)
{
	struct mt7915_dev *dev = phy->dev;
	struct {
		u8 category;
		u8 wlan_idx_lo;
		bool ebf;
		bool ibf;
		bool mu_txbf;
		bool phase_cal;
		u8 wlan_idx_hi;
		u8 _rsv;
	} __packed req = {
		.category = BF_DATA_PACKET_APPLY,
		.wlan_idx_lo = to_wcid_lo(wlan_idx),
		.ebf = ebf,
		.ibf = ibf,
		.phase_cal = phase_cal,
		.wlan_idx_hi = to_wcid_hi(wlan_idx),
	};

	return mt76_mcu_send_msg(&dev->mt76, MCU_EXT_CMD(TXBF_ACTION), &req,
				 sizeof(req), false);
}

static int mt7915_tm_txbf_set_rate(struct mt7915_phy *phy,
				   struct mt76_wcid *wcid)
{
	struct mt7915_dev *dev = phy->dev;
	struct mt76_testmode_entry_data *ed;
	struct mt76_testmode_data *td = &phy->mt76->test;
	struct ieee80211_sta *sta = wcid_to_sta(wcid);
	struct sta_phy rate = {};

	if (!sta)
		return 0;

	ed = mt76_testmode_entry_data(phy->mt76, wcid);
	rate.type = mt76_connac_tm_phy_mode(td->tx_rate_mode);
	rate.bw = mt76_connac_chan_bw(&phy->mt76->chandef);
	rate.nss = ed->tx_rate_nss;
	rate.mcs = ed->tx_rate_idx;
	rate.ldpc = (rate.bw || ed->tx_rate_ldpc) * GENMASK(2, 0);

	return mt7915_mcu_set_fixed_rate_ctrl(dev, phy->monitor_vif, sta,
					      wcid, &rate, RATE_PARAM_FIXED);
}

static int
mt7915_tm_txbf_set_tx(struct mt7915_phy *phy, u16 *val)
{
	struct mt76_testmode_data *td = &phy->mt76->test;
	struct mt7915_pfmu_tag *tag = td->txbf.pfmu_tag;
	bool bf_on = val[0], update = val[3];
	struct mt76_wcid *wcid;

	if (bf_on) {
		mt7915_tm_set_trx(phy, TM_MAC_RX_RXV, false);
		mt7915_mcu_bf_pfmu_tag_read(phy, 2, true);
		SET_T1(INVALID_PROF, 0, false);
		mt7915_tm_txbf_profile_tag_write(phy, 2, tag);

		td->bf_ever_en = true;

		if (update)
			mt7915_tm_txbf_apply_tx(phy, 1, 0, 1, 1);
	} else {
		if (!td->bf_ever_en) {
			if (update)
				mt7915_tm_txbf_apply_tx(phy, 1, 0, 0, 0);
		} else {
			td->bf_ever_en = false;

			mt7915_mcu_bf_pfmu_tag_read(phy, 2, true);
			SET_T1(INVALID_PROF, 0, true);
			mt7915_tm_txbf_profile_tag_write(phy, 2, tag);
		}
	}

	wcid = list_first_entry_or_null(&td->tm_entry_list, struct mt76_wcid, list);
	if (!wcid)
		return -EINVAL;

	mt7915_tm_txbf_set_rate(phy, wcid);

	return 0;
}

static int
mt7915_tm_add_txbf(struct mt7915_phy *phy, struct ieee80211_vif *vif,
		   struct ieee80211_sta *sta, u8 pfmu_idx, u8 nr,
		   u8 nc, bool ebf)
{
	struct mt7915_vif *mvif = (struct mt7915_vif *)vif->drv_priv;
	struct mt7915_sta *msta = (struct mt7915_sta *)sta->drv_priv;
	struct mt7915_dev *dev = phy->dev;
	struct mt76_testmode_data *td = &phy->mt76->test;
	struct sk_buff *skb;
	struct sta_rec_bf *bf;
	struct tlv *tlv;
	u8 ndp_rate, ndpa_rate, rept_poll_rate, bf_bw;

	if (td->tx_rate_mode == MT76_TM_TX_MODE_HE_SU) {
		rept_poll_rate = 0x49;
		ndpa_rate = 0x49;
		ndp_rate = 0;
	} else if (td->tx_rate_mode == MT76_TM_TX_MODE_VHT) {
		rept_poll_rate = 0x9;
		ndpa_rate = 0x9;
		ndp_rate = 0;
	} else {
		rept_poll_rate = 0;
		ndpa_rate = 0;
		if (nr == 1)
			ndp_rate = 8;
		else if (nr == 2)
			ndp_rate = 16;
		else
			ndp_rate = 24;
	}

	/* BF use CMD_CBW instead of TM_CBW */
	bf_bw = mt76_connac_chan_bw(&phy->mt76->chandef);

	skb = mt76_connac_mcu_alloc_sta_req(&dev->mt76, &mvif->mt76,
					    &msta->wcid);
	if (IS_ERR(skb))
		return PTR_ERR(skb);

	tlv = mt76_connac_mcu_add_tlv(skb, STA_REC_BF, sizeof(*bf));
	bf = (struct sta_rec_bf *)tlv;

	bf->pfmu = cpu_to_le16(pfmu_idx);
	bf->sounding_phy = 1;
	bf->bf_cap = ebf;
	bf->ncol = nc;
	bf->nrow = nr;
	bf->ndp_rate = ndp_rate;
	bf->ndpa_rate = ndpa_rate;
	bf->rept_poll_rate = rept_poll_rate;
	bf->bw = bf_bw;
	bf->ibf_timeout = 0xff;
	bf->tx_mode = mt76_connac_tm_phy_mode(td->tx_rate_mode);

	if (ebf) {
		bf->mem[0].row = 0;
		bf->mem[1].row = 1;
		bf->mem[2].row = 2;
		bf->mem[3].row = 3;
	} else {
		bf->mem[0].row = 4;
		bf->mem[1].row = 5;
		bf->mem[2].row = 6;
		bf->mem[3].row = 7;
	}

	return mt76_mcu_skb_send_msg(&dev->mt76, skb,
				     MCU_EXT_CMD(STA_REC_UPDATE), true);
}

static int
mt7915_tm_txbf_profile_update(struct mt7915_phy *phy, u16 *val, bool ebf)
{
#define MT_ARB_IBF_ENABLE	(BIT(0) | GENMASK(9, 8))
	struct mt76_testmode_data *td = &phy->mt76->test;
	struct mt7915_pfmu_tag *tag = td->txbf.pfmu_tag;
	struct ieee80211_vif *vif = phy->monitor_vif;
	struct mt7915_dev *dev = phy->dev;
	u8 pfmu_idx = val[0], nc = val[2], nr;
	struct mt76_wcid *wcid;
	int ret;

	if (td->tx_antenna_mask == 3)
		nr = 1;
	else if (td->tx_antenna_mask == 7)
		nr = 2;
	else
		nr = 3;

	memset(tag, 0, sizeof(*tag));
	SET_T1(PFMU_IDX, 0, pfmu_idx);
	SET_T1(EBF, 0, ebf);
	SET_T1(NR, 0, nr);
	SET_T1(NC, 0, nc);
	SET_T1(INVALID_PROF, 0, true);
	SET_T1(DATA_BW, 0, mt76_connac_chan_bw(&phy->mt76->chandef));
	SET_T2(SE_IDX, 0, td->tx_spe_idx);

	if (ebf) {
		SET_T1(ROW_ID_LO, 1, 0);
		SET_T1(ROW_ID_HI, 1, 1);
		SET_T1(ROW_ID_LO, 2, 2);
		SET_T1(ROW_ID_HI, 2, 3);
		SET_T1(LM, 0, mt76_connac_tm_bf_lm(td->tx_rate_mode));
	} else {
		SET_T1(ROW_ID_LO, 1, 4);
		SET_T1(ROW_ID_HI, 1, 5);
		SET_T1(ROW_ID_LO, 2, 6);
		SET_T1(ROW_ID_HI, 2, 7);
		SET_T1(LM, 0, mt76_connac_tm_bf_lm(MT76_TM_TX_MODE_OFDM));

		SET_T2(IBF_TIMEOUT, 1, 0xff);
		SET_T2(IBF_NR, 2, nr);
	}

	ret = mt7915_tm_txbf_profile_tag_write(phy, pfmu_idx, tag);
	if (ret)
		return ret;

	wcid = list_first_entry_or_null(&td->tm_entry_list, struct mt76_wcid, list);
	if (!wcid)
		return -EINVAL;

	ret = mt7915_tm_add_txbf(phy, vif, wcid_to_sta(wcid), pfmu_idx, nr, nc, ebf);
	if (ret)
		return ret;

	if (td->ebf) {
		mt76_set(dev, MT_ARB_TQSAXM0(phy->mt76->band_idx), MT_ARB_TQSAXM_ALTX_START_MASK);
		dev_info(dev->mt76.dev, "Set TX queue start CR for AX management (0x%x) = 0x%x\n",
			 MT_ARB_TQSAXM0(phy->mt76->band_idx),
			 mt76_rr(dev, MT_ARB_TQSAXM0(phy->mt76->band_idx)));
	} else if (!td->ebf && ebf) {
		/* iBF's ebf profile update */
		if (!is_mt7915(&dev->mt76) || !dev->dbdc_support)
			mt76_set(dev, MT_ARB_TQSAXM0(phy->mt76->band_idx), MT_ARB_IBF_ENABLE);
		dev_info(dev->mt76.dev, "Set TX queue start CR for AX management (0x%x) = 0x%x\n",
			 MT_ARB_TQSAXM0(phy->mt76->band_idx),
			 mt76_rr(dev, MT_ARB_TQSAXM0(phy->mt76->band_idx)));
	}

	return 0;
}

static int
mt7915_tm_txbf_phase_cal(struct mt7915_phy *phy, u16 *val)
{
#define GROUP_L		0
#define GROUP_M		1
#define GROUP_H		2
	struct mt7915_dev *dev = phy->dev;
	struct {
		u8 category;
		u8 group_l_m_n;
		u8 group;
		bool dbdc_idx;
		u8 cal_type;
		u8 lna_gain_level;
		u8 _rsv[2];
	} __packed req = {
		.category = BF_PHASE_CAL,
		.group = val[0],
		.group_l_m_n = val[1],
		.dbdc_idx = phy->mt76->band_idx,
		.cal_type = val[3],
		.lna_gain_level = val[4],
	};
	struct mt7915_txbf_phase *phase =
		(struct mt7915_txbf_phase *)dev->mt76.txbf_phase_cal;

	if (!phase || req.group >= MAX_PHASE_GROUP_NUM)
		return -EINVAL;

	phase[req.group].status = 0;

	return mt76_mcu_send_msg(&dev->mt76, MCU_EXT_CMD(TXBF_ACTION), &req,
				 sizeof(req), true);
}

static int
mt7915_tm_txbf_profile_update_all(struct mt7915_phy *phy, u16 *val)
{
#define MT7915_TXBF_PFMU_DATA_LEN	(MT7915_TXBF_SUBCAR_NUM * sizeof(struct mt7915_pfmu_data))
	struct mt76_testmode_data *td = &phy->mt76->test;
	u8 nss = hweight8(td->tx_antenna_mask);
	struct mt7915_pfmu_data *pfmu_data;
	struct mt7915_dev *dev = phy->dev;
	u16 pfmu_idx = val[0];
	u16 subc_id = val[1];
	u16 angle11 = val[2];
	u16 angle21 = val[3];
	u16 angle31 = val[4];
	u16 angle41 = val[5];
	s16 phi11 = 0, phi21 = 0, phi31 = 0;

	if (!td->txbf.pfmu_data ||
	    subc_id > MT7915_TXBF_SUBCAR_NUM - 1)
		return -EINVAL;

	if (nss == 2) {
		phi11 = (s16)(angle21 - angle11);
	} else if (nss == 3) {
		phi11 = (s16)(angle31 - angle11);
		phi21 = (s16)(angle31 - angle21);
	} else {
		phi11 = (s16)(angle41 - angle11);
		phi21 = (s16)(angle41 - angle21);
		phi31 = (s16)(angle41 - angle31);
	}

	pfmu_data = (struct mt7915_pfmu_data *)td->txbf.pfmu_data;
	pfmu_data = &pfmu_data[subc_id];

	if (subc_id < 32)
		pfmu_data->subc_idx = cpu_to_le16(subc_id + 224);
	else
		pfmu_data->subc_idx = cpu_to_le16(subc_id - 32);
	pfmu_data->phi11 = cpu_to_le16(phi11);
	pfmu_data->phi21 = cpu_to_le16(phi21);
	pfmu_data->phi31 = cpu_to_le16(phi31);
	if (subc_id == MT7915_TXBF_SUBCAR_NUM - 1) {
		struct {
			u8 format_id;
			u8 pfmu_idx;
			u8 dbdc_idx;
			u8 _rsv;
			u8 buf[MT7915_TXBF_PFMU_DATA_LEN];
		} __packed req = {
			.format_id = BF_PROFILE_WRITE_20M_ALL,
			.pfmu_idx = pfmu_idx,
			.dbdc_idx = phy != &dev->phy,
		};

		memcpy(req.buf, td->txbf.pfmu_data, MT7915_TXBF_PFMU_DATA_LEN);

		return mt76_mcu_send_msg(&dev->mt76, MCU_EXT_CMD(TXBF_ACTION),
					 &req, sizeof(req), true);
	}

	return 0;
}

static int
mt7915_tm_txbf_e2p_update(struct mt7915_phy *phy)
{
#define TXBF_PHASE_G0_EEPROM_START_OFFSET		0x651
#define TXBF_PHASE_G0_EEPROM_START_OFFSET_7976		0x60a
	struct mt7915_txbf_phase *phase, *p;
	struct mt7915_dev *dev = phy->dev;
	u8 *eeprom = dev->mt76.eeprom.data;
	bool is_7976;
	u16 offset;
	int i;

	is_7976 = mt7915_check_adie(dev, false) || is_mt7916(&dev->mt76);
	offset = is_7976 ? TXBF_PHASE_G0_EEPROM_START_OFFSET_7976 :
			   TXBF_PHASE_G0_EEPROM_START_OFFSET;

	phase = (struct mt7915_txbf_phase *)dev->mt76.txbf_phase_cal;
	for (i = 0; i < MAX_PHASE_GROUP_NUM; i++) {
		p = &phase[i];

		if (!p->status)
			continue;

		/* copy phase cal data to eeprom */
		memcpy(eeprom + offset + i * sizeof(p->phase), &p->phase,
		       sizeof(p->phase));
	}

	return 0;
}

static int
mt7915_tm_trigger_sounding(struct mt7915_phy *phy, u16 *val, bool en)
{
	struct mt7915_dev *dev = phy->dev;
	u8 sounding_mode = val[0];
	u8 mu_num = val[1];
	u32 sounding_interval = (u32)val[2] << 2;	/* input unit: 4ms */
	struct {
		u8 cmd_category_id;
		u8 sounding_mode;
		u8 mu_num;
		u8 rsv;
		u8 wlan_idx[4];
		u32 sounding_interval;		/* unit: ms */
	} __packed req = {
		.cmd_category_id = en ? BF_SOUNDING_ON : BF_SOUNDING_OFF,
		.sounding_mode = sounding_mode,
		.mu_num = mu_num,
		.sounding_interval = cpu_to_le32(sounding_interval),
		.wlan_idx[0] = val[3],
		.wlan_idx[1] = val[4],
		.wlan_idx[2] = val[5],
		.wlan_idx[3] = val[6],
	};

	if (sounding_mode > SOUNDING_MODE_MAX)
		return -EINVAL;

	/* Enable Tx MAC HW before trigger sounding */
	if (en)
		mt7915_tm_set_trx(phy, TM_MAC_TX, true);

	return mt76_mcu_send_msg(&dev->mt76, MCU_EXT_CMD(TXBF_ACTION),
				 &req, sizeof(req), true);
}

static int
mt7915_tm_set_txbf(struct mt7915_phy *phy)
{
#define TXBF_IS_DUT_MASK	BIT(0)
#define TXBF_EBF_MASK		BIT(1)
	struct mt76_testmode_data *td = &phy->mt76->test;
	u16 *val = td->txbf_param;

	dev_info(phy->dev->mt76.dev, "ibf cal process: act = %u, val = %u, %u, %u, %u, %u, %u, %u\n",
		 td->txbf_act, val[0], val[1], val[2], val[3], val[4], val[5], val[6]);

	switch (td->txbf_act) {
	case MT76_TM_TXBF_ACT_GOLDEN_INIT:
	case MT76_TM_TXBF_ACT_INIT:
	case MT76_TM_TX_EBF_ACT_GOLDEN_INIT:
	case MT76_TM_TX_EBF_ACT_INIT:
		td->ebf = !!u32_get_bits(td->txbf_act, TXBF_EBF_MASK);
		td->is_txbf_dut = !!u32_get_bits(td->txbf_act, TXBF_IS_DUT_MASK);
		return mt7915_tm_txbf_init(phy, val);
	case MT76_TM_TXBF_ACT_UPDATE_CH:
		mt7915_tm_update_channel(phy);
		break;
	case MT76_TM_TXBF_ACT_PHASE_COMP:
		return mt7915_tm_txbf_phase_comp(phy, val);
	case MT76_TM_TXBF_ACT_TX_PREP:
		return mt7915_tm_txbf_set_tx(phy, val);
	case MT76_TM_TXBF_ACT_IBF_PROF_UPDATE:
		return mt7915_tm_txbf_profile_update(phy, val, false);
	case MT76_TM_TXBF_ACT_EBF_PROF_UPDATE:
		return mt7915_tm_txbf_profile_update(phy, val, true);
	case MT76_TM_TXBF_ACT_PHASE_CAL:
		return mt7915_tm_txbf_phase_cal(phy, val);
	case MT76_TM_TXBF_ACT_PROF_UPDATE_ALL_CMD:
	case MT76_TM_TXBF_ACT_PROF_UPDATE_ALL:
		return mt7915_tm_txbf_profile_update_all(phy, val);
	case MT76_TM_TXBF_ACT_E2P_UPDATE:
		return mt7915_tm_txbf_e2p_update(phy);
	case MT76_TM_TXBF_ACT_APPLY_TX: {
		u16 wlan_idx = val[0];
		bool ebf = !!val[1], ibf = !!val[2], phase_cal = !!val[4];

		return mt7915_tm_txbf_apply_tx(phy, wlan_idx, ebf, ibf, phase_cal);
	}
	case MT76_TM_TXBF_ACT_TRIGGER_SOUNDING:
		return mt7915_tm_trigger_sounding(phy, val, true);
	case MT76_TM_TXBF_ACT_STOP_SOUNDING:
		memset(val, 0, sizeof(td->txbf_param));
		return mt7915_tm_trigger_sounding(phy, val, false);
	case MT76_TM_TXBF_ACT_PROFILE_TAG_READ:
	case MT76_TM_TXBF_ACT_PROFILE_TAG_WRITE:
	case MT76_TM_TXBF_ACT_PROFILE_TAG_INVALID: {
		u8 pfmu_idx = val[0];
		bool bfer = !!val[1];
		struct mt7915_dev *dev = phy->dev;
		struct mt7915_pfmu_tag *tag = td->txbf.pfmu_tag;

		if (!tag) {
			dev_err(dev->mt76.dev,
				"pfmu tag is not initialized!\n");
			return 0;
		}

		if (td->txbf_act == MT76_TM_TXBF_ACT_PROFILE_TAG_WRITE)
			return mt7915_tm_txbf_profile_tag_write(phy, pfmu_idx, tag);
		else if (td->txbf_act == MT76_TM_TXBF_ACT_PROFILE_TAG_READ)
			return mt7915_mcu_bf_pfmu_tag_read(phy, pfmu_idx, bfer);

		SET_T1(INVALID_PROF, 0, !!val[0]);

		return 0;
	}
	case MT76_TM_TXBF_ACT_STA_REC_READ:
		return mt7915_mcu_bf_starec_read(phy, val[0]);
	default:
		break;
	};

	return 0;
}

static int
mt7915_tm_entry_add(struct mt7915_phy *phy, u8 aid)
{
	struct mt76_testmode_data *td = &phy->mt76->test;
	struct mt76_testmode_entry_data *ed;
	struct ieee80211_sband_iftype_data *sdata;
	struct ieee80211_supported_band *sband;
	struct ieee80211_sta *sta;
	struct mt7915_sta *msta;
	int tid, ret;

	if (td->entry_num >= MT_TM_MAX_MU_STA)
		return -EINVAL;

	sta = kzalloc(sizeof(*sta) + phy->mt76->hw->sta_data_size +
		      sizeof(*ed), GFP_KERNEL);
	if (!sta)
		return -ENOMEM;

	msta = (struct mt7915_sta *)sta->drv_priv;
	ed = mt76_testmode_entry_data(phy->mt76, &msta->wcid);
	memcpy(ed, &td->ed, sizeof(*ed));

	if (phy->mt76->chandef.chan->band == NL80211_BAND_5GHZ) {
		sband = &phy->mt76->sband_5g.sband;
		sdata = phy->iftype[NL80211_BAND_5GHZ];
	} else if (phy->mt76->chandef.chan->band == NL80211_BAND_6GHZ) {
		sband = &phy->mt76->sband_6g.sband;
		sdata = phy->iftype[NL80211_BAND_6GHZ];
	} else {
		sband = &phy->mt76->sband_2g.sband;
		sdata = phy->iftype[NL80211_BAND_2GHZ];
	}

	memcpy(sta->addr, ed->addr[0], ETH_ALEN);
	if (td->bf_en)
		memcpy(sta->addr, td->addr[0], ETH_ALEN);

	sta->deflink.sta = sta;
	if (td->tx_rate_mode >= MT76_TM_TX_MODE_HT)
		memcpy(&sta->deflink.ht_cap, &sband->ht_cap, sizeof(sta->deflink.ht_cap));
	if (td->tx_rate_mode >= MT76_TM_TX_MODE_VHT)
		memcpy(&sta->deflink.vht_cap, &sband->vht_cap, sizeof(sta->deflink.vht_cap));
	if (td->tx_rate_mode >= MT76_TM_TX_MODE_HE_SU)
		memcpy(&sta->deflink.he_cap, &sdata[NL80211_IFTYPE_STATION].he_cap,
		       sizeof(sta->deflink.he_cap));
	sta->aid = aid;
	sta->wme = 1;

	ret = mt7915_mac_sta_add(&phy->dev->mt76, phy->monitor_vif, sta);
	if (ret) {
		kfree(sta);
		return ret;
	}

	msta->wcid.sta = 1;
	msta->wcid.sta_disabled = 0;
	mt76_wcid_init(&msta->wcid, phy->mt76->band_idx);

	/* prevent from starting tx ba session */
	for (tid = 0; tid < 8; tid++)
		set_bit(tid, &msta->wcid.ampdu_state);

	list_add_tail(&msta->wcid.list, &td->tm_entry_list);
	td->entry_num++;

	mt7915_mcu_add_bss_info(phy, phy->monitor_vif, true);

	if (td->bf_en) {
		mt7915_tm_set_ipg_params(phy, td->tx_ipg, true);
		mt7915_tm_set_tam_arb(phy, td->bf_en, 0);
		mt7915_tm_txbf_set_rate(phy, &msta->wcid);
	}

	return 0;
}

static void
mt7915_tm_entry_remove(struct mt7915_phy *phy, u8 aid)
{
	struct mt76_testmode_data *td = &phy->mt76->test;
	struct mt76_wcid *wcid, *tmp;

	if (list_empty(&td->tm_entry_list))
		return;

	list_for_each_entry_safe(wcid, tmp, &td->tm_entry_list, list) {
		struct mt76_testmode_entry_data *ed;
		struct mt7915_dev *dev = phy->dev;
		struct ieee80211_sta *sta;

		ed = mt76_testmode_entry_data(phy->mt76, wcid);
		if (aid && ed->aid != aid)
			continue;

		sta = wcid_to_sta(wcid);
		mt7915_mac_sta_remove(&dev->mt76, phy->monitor_vif, sta);
		mt76_wcid_mask_clear(dev->mt76.wcid_mask, wcid->idx);

		list_del_init(&wcid->list);
		kfree(sta);
		td->entry_num--;
	}
}

static int
mt7915_tm_set_entry(struct mt7915_phy *phy)
{
	struct mt76_testmode_data *td = &phy->mt76->test;
	struct mt76_testmode_entry_data *ed;
	struct mt76_wcid *wcid;

	if (!td->aid) {
		if (td->state > MT76_TM_STATE_IDLE)
			mt76_testmode_set_state(phy->mt76, MT76_TM_STATE_IDLE);
		mt7915_tm_entry_remove(phy, td->aid);
		return 0;
	}

	mt76_tm_for_each_entry(phy->mt76, wcid, ed) {
		if (ed->aid == td->aid) {
			struct sk_buff *skb;

			local_bh_disable();
			skb = ed->tx_skb;
			memcpy(ed, &td->ed, sizeof(*ed));
			ed->tx_skb = skb;
			local_bh_enable();

			return 0;
		}
	}

	return mt7915_tm_entry_add(phy, td->aid);
}

static void
mt7915_tm_update_params(struct mt7915_phy *phy, u32 changed)
{
	struct mt76_testmode_data *td = &phy->mt76->test;
	bool en = mt76_testmode_enabled(phy->mt76);

	if (!changed)
		return;

	if (changed & BIT(TM_CHANGED_FREQ_OFFSET))
		mt7915_tm_set_freq_offset(phy, en, en ? td->freq_offset : 0);
	if (changed & BIT(TM_CHANGED_TXPOWER))
		mt7915_tm_set_tx_power(phy);
	if (changed & BIT(TM_CHANGED_SKU_EN)) {
		phy->sku_limit_en = td->sku_en;
		phy->sku_path_en = td->sku_en;
		mt7915_mcu_set_sku_en(phy);
		mt7915_mcu_set_txpower_sku(phy);
	}
	if (changed & BIT(TM_CHANGED_AID))
		mt7915_tm_set_entry(phy);
	if (changed & BIT(TM_CHANGED_CFG))
		mt7915_tm_set_cfg(phy);
	if (changed & BIT(TM_CHANGED_TXBF_ACT))
		mt7915_tm_set_txbf(phy);
	if (changed & BIT(TM_CHANGED_OFF_CHAN_CH) ||
	    changed & BIT(TM_CHANGED_OFF_CHAN_CENTER_CH) ||
	    changed & BIT(TM_CHANGED_OFF_CHAN_BW))
		mt7915_tm_set_offchan(phy);
	if ((changed & BIT(TM_CHANGED_IPI_THRESHOLD)) &&
	    (changed & BIT(TM_CHANGED_IPI_PERIOD)))
		mt7915_tm_set_ipi(phy);
	if (changed & BIT(TM_CHANGED_IPI_RESET))
		mt7915_tm_reset_ipi(phy);
}

static int
mt7915_tm_set_state(struct mt76_phy *mphy, enum mt76_testmode_state state)
{
	struct mt76_testmode_data *td = &mphy->test;
	struct mt7915_phy *phy = mphy->priv;
	enum mt76_testmode_state prev_state = td->state;

	if (!phy->monitor_vif) {
		dev_err(phy->dev->mt76.dev, "Please make sure monitor interface is up\n");
		return -ENOTCONN;
	}

	mphy->test.state = state;

	if (prev_state == MT76_TM_STATE_TX_FRAMES ||
	    state == MT76_TM_STATE_TX_FRAMES)
		mt7915_tm_set_tx_frames(phy, state == MT76_TM_STATE_TX_FRAMES);
	else if (prev_state == MT76_TM_STATE_RX_FRAMES ||
		 state == MT76_TM_STATE_RX_FRAMES)
		mt7915_tm_set_rx_frames(phy, state == MT76_TM_STATE_RX_FRAMES);
	else if (prev_state == MT76_TM_STATE_TX_CONT ||
		 state == MT76_TM_STATE_TX_CONT)
		mt7915_tm_set_tx_cont(phy, state == MT76_TM_STATE_TX_CONT);
	else if (prev_state == MT76_TM_STATE_OFF ||
		 state == MT76_TM_STATE_OFF)
		mt7915_tm_init(phy, !(state == MT76_TM_STATE_OFF));
	else if (state >= MT76_TM_STATE_GROUP_PRECAL && state <= MT76_TM_STATE_GROUP_PRECAL_CLEAN)
		return mt7915_tm_group_precal(phy, state);
	else if (state >= MT76_TM_STATE_DPD_2G && state <= MT76_TM_STATE_DPD_CLEAN)
		return mt7915_tm_dpd_precal(phy, state);

	if ((state == MT76_TM_STATE_IDLE &&
	     prev_state == MT76_TM_STATE_OFF) ||
	    (state == MT76_TM_STATE_OFF &&
	     prev_state == MT76_TM_STATE_IDLE)) {
		u32 changed = 0;
		int i, ret;

		for (i = 0; i < ARRAY_SIZE(tm_change_map); i++) {
			u16 cur = tm_change_map[i];

			if (td->param_set[cur / 32] & BIT(cur % 32))
				changed |= BIT(i);
		}

		ret = mt7915_tm_check_antenna(phy);
		if (ret)
			return ret;

		mt7915_tm_update_params(phy, changed);
	}

	return 0;
}

static int
mt7915_tm_set_params(struct mt76_phy *mphy, struct nlattr **tb,
		     enum mt76_testmode_state new_state)
{
	struct mt76_testmode_data *td = &mphy->test;
	struct mt7915_phy *phy = mphy->priv;
	u32 changed = 0;
	int i, ret;

	BUILD_BUG_ON(NUM_TM_CHANGED >= 32);

	if (new_state == MT76_TM_STATE_OFF ||
	    td->state == MT76_TM_STATE_OFF)
		return 0;

	ret = mt7915_tm_check_antenna(phy);
	if (ret)
		return ret;

	for (i = 0; i < ARRAY_SIZE(tm_change_map); i++) {
		if (tb[tm_change_map[i]])
			changed |= BIT(i);
	}

	mt7915_tm_update_params(phy, changed);

	return 0;
}

static int
mt7915_tm_dump_stats(struct mt76_phy *mphy, struct sk_buff *msg)
{
	struct mt76_testmode_data *td = &mphy->test;
	struct mt7915_phy *phy = mphy->priv;
	struct mt7915_dev *dev = phy->dev;

	if (td->tx_rate_mode == MT76_TM_TX_MODE_HE_MU)
		td->tx_done += mt76_rr(dev, MT_MIB_DR8(phy != &dev->phy));

	return mt7915_tm_get_rx_stats(phy, false);
}

static int
mt7915_tm_write_back_to_efuse(struct mt7915_dev *dev)
{
	struct mt7915_mcu_eeprom_info req = {};
	u8 read_buf[MT76_TM_EEPROM_BLOCK_SIZE];
	u8 *eeprom = dev->mt76.eeprom.data;
	int i, ret;

	/* prevent from damaging chip id in efuse */
	if (mt76_chip(&dev->mt76) != get_unaligned_le16(eeprom))
		return -EINVAL;

	for (i = 0; i < mt7915_eeprom_size(dev); i += MT76_TM_EEPROM_BLOCK_SIZE) {
		req.addr = cpu_to_le32(i);
		memcpy(req.data, eeprom + i, MT76_TM_EEPROM_BLOCK_SIZE);

		memset(read_buf, 0, sizeof(read_buf));
		ret = mt7915_mcu_get_eeprom(dev, i, read_buf);
		if (ret < 0)
			return ret;

		if (!memcmp(req.data, read_buf, MT76_TM_EEPROM_BLOCK_SIZE))
			continue;

		ret = mt76_mcu_send_msg(&dev->mt76, MCU_EXT_CMD(EFUSE_ACCESS),
					&req, sizeof(req), true);
		if (ret)
			return ret;
	}

	return 0;
}

static int
mt7915_tm_set_eeprom(struct mt76_phy *mphy, u32 offset, u8 *val, u8 action)
{
	struct mt7915_phy *phy = mphy->priv;
	struct mt7915_dev *dev = phy->dev;
	u8 *eeprom = dev->mt76.eeprom.data;
	int ret = 0;

	switch (action) {
	case MT76_TM_EEPROM_ACTION_UPDATE_DATA:
		if (offset > mt7915_eeprom_size(dev) ||
		    offset + MT76_TM_EEPROM_BLOCK_SIZE > mt7915_eeprom_size(dev))
			return -EINVAL;

		memcpy(eeprom + offset, val, MT76_TM_EEPROM_BLOCK_SIZE);
		break;
	case MT76_TM_EEPROM_ACTION_UPDATE_BUFFER_MODE:
		ret = mt7915_mcu_set_eeprom(dev);
		break;
	case MT76_TM_EEPROM_ACTION_WRITE_TO_EFUSE:
		ret = mt7915_tm_write_back_to_efuse(dev);
		break;
	default:
		break;
	}

	return ret;
}

const struct mt76_testmode_ops mt7915_testmode_ops = {
	.set_state = mt7915_tm_set_state,
	.set_params = mt7915_tm_set_params,
	.dump_stats = mt7915_tm_dump_stats,
	.reset_rx_stats = mt7915_tm_reset_rx_stats,
	.set_eeprom = mt7915_tm_set_eeprom,
};
