// SPDX-License-Identifier: BSD-3-Clause-Clear
/* Copyright (C) 2020 MediaTek Inc. */

#include <linux/firmware.h>
#include <linux/moduleparam.h>
#include "mt7915.h"
#include "eeprom.h"

static bool enable_6ghz;
module_param(enable_6ghz, bool, 0644);
MODULE_PARM_DESC(enable_6ghz, "Enable 6 GHz instead of 5 GHz on hardware that supports both");

const struct ieee80211_channel dpd_2g_ch_list_bw20[] = {
	CHAN2G(3, 2422),
	CHAN2G(7, 2442),
	CHAN2G(11, 2462)
};

const struct ieee80211_channel dpd_5g_ch_list_bw20_7915[] = {
	CHAN5G(36, 5180),
	CHAN5G(40, 5200),
	CHAN5G(44, 5220),
	CHAN5G(48, 5240),
	CHAN5G(52, 5260),
	CHAN5G(56, 5280),
	CHAN5G(60, 5300),
	CHAN5G(64, 5320),
	CHAN5G(100, 5500),
	CHAN5G(104, 5520),
	CHAN5G(108, 5540),
	CHAN5G(112, 5560),
	CHAN5G(116, 5580),
	CHAN5G(120, 5600),
	CHAN5G(124, 5620),
	CHAN5G(128, 5640),
	CHAN5G(132, 5660),
	CHAN5G(136, 5680),
	CHAN5G(140, 5700),
	CHAN5G(149, 5745),
	CHAN5G(153, 5765),
	CHAN5G(157, 5785),
	CHAN5G(161, 5805),
	CHAN5G(165, 5825),
};

const struct ieee80211_channel dpd_5g_ch_list_bw20[] = {
	CHAN5G(36, 5180),
	CHAN5G(40, 5200),
	CHAN5G(44, 5220),
	CHAN5G(48, 5240),
	CHAN5G(52, 5260),
	CHAN5G(56, 5280),
	CHAN5G(60, 5300),
	CHAN5G(64, 5320),
	CHAN5G(100, 5500),
	CHAN5G(104, 5520),
	CHAN5G(108, 5540),
	CHAN5G(112, 5560),
	CHAN5G(116, 5580),
	CHAN5G(120, 5600),
	CHAN5G(124, 5620),
	CHAN5G(128, 5640),
	CHAN5G(132, 5660),
	CHAN5G(136, 5680),
	CHAN5G(140, 5700),
	CHAN5G(144, 5720),
	CHAN5G(149, 5745),
	CHAN5G(153, 5765),
	CHAN5G(157, 5785),
	CHAN5G(161, 5805),
	CHAN5G(165, 5825),
	CHAN5G(169, 5845),
	CHAN5G(173, 5865),
	CHAN5G(177, 5885),
};

const struct ieee80211_channel dpd_5g_ch_list_bw160[] = {
	CHAN5G(50, 5250),
	CHAN5G(114, 5570),
	CHAN5G(163, 5815)
};

const struct ieee80211_channel dpd_6g_ch_list_bw20[] = {
	CHAN6G(1, 5955),
	CHAN6G(5, 5975),
	CHAN6G(9, 5995),
	CHAN6G(13, 6015),
	CHAN6G(17, 6035),
	CHAN6G(21, 6055),
	CHAN6G(25, 6075),
	CHAN6G(29, 6095),
	CHAN6G(33, 6115),
	CHAN6G(37, 6135),
	CHAN6G(41, 6155),
	CHAN6G(45, 6175),
	CHAN6G(49, 6195),
	CHAN6G(53, 6215),
	CHAN6G(57, 6235),
	CHAN6G(61, 6255),
	CHAN6G(65, 6275),
	CHAN6G(69, 6295),
	CHAN6G(73, 6315),
	CHAN6G(77, 6335),
	CHAN6G(81, 6355),
	CHAN6G(85, 6375),
	CHAN6G(89, 6395),
	CHAN6G(93, 6415),
	CHAN6G(97, 6435),
	CHAN6G(101, 6455),
	CHAN6G(105, 6475),
	CHAN6G(109, 6495),
	CHAN6G(113, 6515),
	CHAN6G(117, 6535),
	CHAN6G(121, 6555),
	CHAN6G(125, 6575),
	CHAN6G(129, 6595),
	CHAN6G(133, 6615),
	CHAN6G(137, 6635),
	CHAN6G(141, 6655),
	CHAN6G(145, 6675),
	CHAN6G(149, 6695),
	CHAN6G(153, 6715),
	CHAN6G(157, 6735),
	CHAN6G(161, 6755),
	CHAN6G(165, 6775),
	CHAN6G(169, 6795),
	CHAN6G(173, 6815),
	CHAN6G(177, 6835),
	CHAN6G(181, 6855),
	CHAN6G(185, 6875),
	CHAN6G(189, 6895),
	CHAN6G(193, 6915),
	CHAN6G(197, 6935),
	CHAN6G(201, 6955),
	CHAN6G(205, 6975),
	CHAN6G(209, 6995),
	CHAN6G(213, 7015),
	CHAN6G(217, 7035),
	CHAN6G(221, 7055),
	CHAN6G(225, 7075),
	CHAN6G(229, 7095),
	CHAN6G(233, 7115),
};

const struct ieee80211_channel dpd_6g_ch_list_bw160[] = {
	CHAN6G(15, 6025),
	CHAN6G(47, 6185),
	CHAN6G(79, 6345),
	CHAN6G(111, 6505),
	CHAN6G(143, 6665),
	CHAN6G(175, 6825),
	CHAN6G(207, 6985)
};

static int
mt7915_eeprom_precal_load_binfile(struct mt7915_dev *dev, u32 offs)
{
	struct mt76_dev *mdev = &dev->mt76;
	const struct firmware *fw = NULL;
	size_t total_size;
	int ret;

	ret = request_firmware(&fw, mdev->bin_file_name, mdev->dev);
	if (ret)
		return ret;

	if (!fw || !fw->data) {
		dev_err(mdev->dev, "Invalid bin (bin file mode), load precal fail\n");
		ret = -EINVAL;
		goto out;
	}

	if (check_add_overflow(offs, mdev->cal.size, &total_size) ||
	    total_size > fw->size) {
		dev_err(dev->mt76.dev, "Invalid binfile size for precal\n");
		ret = -EINVAL;
		goto out;
	}

	memcpy(mdev->cal.data, fw->data + offs, mdev->cal.size);

out:
	release_firmware(fw);

	return ret;
}

static int mt7915_eeprom_precal_load(struct mt7915_dev *dev)
{
	struct mt76_dev *mdev = &dev->mt76;
	u8 *eeprom = mdev->eeprom.data;
	u32 offs = is_mt7915(&dev->mt76) ? MT_EE_DO_PRECAL : MT_EE_DO_PRECAL_V2;
	u32 val = eeprom[offs];
	int ret;

	if (!val)
		return 0;

	ret = mt76_eeprom_precal_alloc(mdev);
	if (ret)
		goto out;

	offs = is_mt7915(&dev->mt76) ? MT_EE_PRECAL : MT_EE_PRECAL_V2;

	if (dev->eeprom_mode == EEPROM_MODE_BIN) {
		ret = mt7915_eeprom_precal_load_binfile(dev, offs);
		if (ret)
			goto out;

		return 0;
	}

	ret = mt76_get_of_data_from_mtd(mdev, mdev->cal.data, offs, mdev->cal.size);
	if (!ret)
		return ret;

	ret = mt76_get_of_data_from_nvmem(mdev, mdev->cal.data, "precal", mdev->cal.size);
	if (!ret)
		return ret;

out:
	dev_warn(mdev->dev, "missing precal data, size=%ld\n", mdev->cal.size);
	mt76_eeprom_precal_free(mdev);

	return ret;
}

int mt7915_eeprom_precal_init(struct mt7915_dev *dev)
{
	struct mt7915_phy *ext_phy;

	if (dev->eeprom_mode != EEPROM_MODE_FLASH &&
	    dev->eeprom_mode != EEPROM_MODE_BIN)
		return 0;

	switch (mt76_chip(&dev->mt76)) {
	case 0x7906:
		ext_phy = mt7915_ext_phy(dev);
		if (!ext_phy)
			return -EINVAL;

		dev->precal.rev = ext_phy->mt76->cap.has_6ghz ?
				  mt7916_precal_rev_26g : mt7916_precal_rev;
		break;
	case 0x7981:
		dev->precal.rev = mt7981_precal_rev;

		break;
	case 0x7986:
		dev->precal.rev = mt7915_check_adie(dev, false) ?
				  mt7916_precal_rev_26g : mt7916_precal_rev;
		break;
	case 0x7915:
	default:
		dev->precal.rev = mt7915_precal_rev;
		break;
	}

	dev->precal.group_size = PRECAL(GROUP_SIZE) + PRECAL(ADCDCOC_SIZE);

	dev->precal.ch_num_2g_bw20 = ARRAY_SIZE(dpd_2g_ch_list_bw20);
	if (is_mt7915(&dev->mt76)) {
		dev->precal.ch_num_5g_bw20 = ARRAY_SIZE(dpd_5g_ch_list_bw20_7915);
		dev->precal.ch_num_5g_bw160 = 0;
		dev->precal.ch_num_6g_bw20 = 0;
		dev->precal.ch_num_6g_bw160 = 0;
	} else {
		dev->precal.ch_num_5g_bw20 = ARRAY_SIZE(dpd_5g_ch_list_bw20);
		dev->precal.ch_num_5g_bw160 = ARRAY_SIZE(dpd_5g_ch_list_bw160);
		dev->precal.ch_num_6g_bw20 = ARRAY_SIZE(dpd_6g_ch_list_bw20);
		dev->precal.ch_num_6g_bw160 = ARRAY_SIZE(dpd_6g_ch_list_bw160);
	}

	dev->precal.dpd_size = (dev->precal.ch_num_2g_bw20 +
				dev->precal.ch_num_5g_bw20 + dev->precal.ch_num_5g_bw160 +
				dev->precal.ch_num_6g_bw20 + dev->precal.ch_num_6g_bw160) *
			       PRECAL(DPD_PER_CH_SIZE);
	dev->mt76.cal.size = dev->precal.group_size + dev->precal.dpd_size;
	dev->mt76.cal.data = NULL;
	mt7915_eeprom_precal_load(dev);

	return 0;
}

static int mt7915_check_eeprom(struct mt7915_dev *dev)
{
	u8 *eeprom = dev->mt76.eeprom.data;
	u16 val = get_unaligned_le16(eeprom);

#define CHECK_EEPROM_ERR(match)	(match ? 0 : -EINVAL)
	switch (val) {
	case 0x7915:
		return CHECK_EEPROM_ERR(is_mt7915(&dev->mt76));
	case 0x7916:
		return CHECK_EEPROM_ERR(is_mt7916(&dev->mt76));
	case 0x7981:
		return CHECK_EEPROM_ERR(is_mt7981(&dev->mt76));
	case 0x7986:
		return CHECK_EEPROM_ERR(is_mt7986(&dev->mt76));
	default:
		return -EINVAL;
	}
}

const char *mt7915_eeprom_name(struct mt7915_dev *dev)
{
	if (dev->eeprom_mode == EEPROM_MODE_BIN)
		return dev->mt76.bin_file_name;

	switch (mt76_chip(&dev->mt76)) {
	case 0x7915:
		return dev->dbdc_support ?
		       MT7915_EEPROM_DEFAULT_DBDC : MT7915_EEPROM_DEFAULT;
	case 0x7981: {
		u32 offs = MT_EE_ADIE1_MT7976C_OFFSET;
		u8 buf[MT7915_EEPROM_BLOCK_SIZE];

		memset(buf, 0, MT7915_EEPROM_BLOCK_SIZE);
		if (mt7915_mcu_get_eeprom(dev, offs, buf))
			return MT7981_EEPROM_MT7976_DEFAULT_DBDC;

		/* 7976C for iFEM */
		if (buf[offs % MT7915_EEPROM_BLOCK_SIZE] == 0xc)
			return MT7981_EEPROM_MT7976_DEFAULT_DBDC_INT;
		return MT7981_EEPROM_MT7976_DEFAULT_DBDC;
	}
	case 0x7986:
		switch (mt7915_check_adie(dev, true)) {
		case MT7976_ONE_ADIE_DBDC:
			return MT7986_EEPROM_MT7976_DEFAULT_DBDC;
		case MT7975_ONE_ADIE:
			return MT7986_EEPROM_MT7975_DEFAULT;
		case MT7976_ONE_ADIE:
			return MT7986_EEPROM_MT7976_DEFAULT;
		case MT7975_DUAL_ADIE:
			return MT7986_EEPROM_MT7975_DUAL_DEFAULT;
		case MT7976_DUAL_ADIE:
			return MT7986_EEPROM_MT7976_DUAL_DEFAULT;
		default:
			break;
		}
		return NULL;
	default:
		return MT7916_EEPROM_DEFAULT;
	}
}

static int
mt7915_eeprom_load_default(struct mt7915_dev *dev)
{
	u8 *eeprom = dev->mt76.eeprom.data;
	const struct firmware *fw = NULL;
	int ret;

	ret = request_firmware(&fw, mt7915_eeprom_name(dev), dev->mt76.dev);
	if (ret)
		return ret;

	if (!fw || !fw->data) {
		dev_err(dev->mt76.dev, "Invalid %s\n",
			dev->eeprom_mode == EEPROM_MODE_BIN ? "binfile" : "default bin");
		ret = -EINVAL;
		goto out;
	}

	if (fw->size < mt7915_eeprom_size(dev)) {
		dev_err(dev->mt76.dev, "Invalid %s size\n",
			dev->eeprom_mode == EEPROM_MODE_BIN ? "binfile" : "default bin");
		ret = -EINVAL;
		goto out;
	}

	memcpy(eeprom, fw->data, mt7915_eeprom_size(dev));
	dev->eeprom_mode = EEPROM_MODE_DEFAULT_BIN;

out:
	release_firmware(fw);

	return ret;
}

static int mt7915_eeprom_load(struct mt7915_dev *dev)
{
	int ret;
	u16 eeprom_size = mt7915_eeprom_size(dev);

	ret = mt76_eeprom_init(&dev->mt76, eeprom_size);
	if (ret < 0)
		return ret;

	if (!ret) {
		u8 free_block_num;
		u32 block_num, i;
		u32 eeprom_blk_size = MT7915_EEPROM_BLOCK_SIZE;

		ret = mt7915_mcu_get_eeprom_free_block(dev, &free_block_num);
		if (ret < 0)
			return ret;

		/* efuse info isn't enough */
		if (free_block_num >= 29)
			return -EINVAL;

		/* read eeprom data from efuse */
		block_num = DIV_ROUND_UP(eeprom_size, eeprom_blk_size);
		for (i = 0; i < block_num; i++) {
			ret = mt7915_mcu_get_eeprom(dev, i * eeprom_blk_size, NULL);
			if (ret < 0)
				return ret;
		}

		dev->eeprom_mode = EEPROM_MODE_EFUSE;
	} else {
		dev->eeprom_mode = EEPROM_MODE_FLASH;
	}

	return mt7915_check_eeprom(dev);
}

static int mt7915_eeprom_parse_efuse_hw_cap(struct mt7915_dev *dev)
{
#define WTBL_SIZE_GROUP		GENMASK(1, 0)
	u32 buf;
	int ret;

	ret = mt76_get_of_data_from_nvmem(&dev->mt76, &buf, "variant", 4);
	if (ret)
		return ret;

	dev->limited_wtbl_size = buf & WTBL_SIZE_GROUP;

	return 0;
}

static void mt7915_eeprom_parse_band_config(struct mt7915_phy *phy)
{
	struct mt7915_dev *dev = phy->dev;
	u8 *eeprom = dev->mt76.eeprom.data;
	u8 band = phy->mt76->band_idx;
	u32 val;

	val = eeprom[MT_EE_WIFI_CONF + band];
	val = FIELD_GET(MT_EE_WIFI_CONF0_BAND_SEL, val);

	if (!is_mt7915(&dev->mt76)) {
		switch (val) {
		case MT_EE_V2_BAND_SEL_5GHZ:
			phy->mt76->cap.has_5ghz = true;
			return;
		case MT_EE_V2_BAND_SEL_6GHZ:
			phy->mt76->cap.has_6ghz = true;
			return;
		case MT_EE_V2_BAND_SEL_5GHZ_6GHZ:
			if (enable_6ghz) {
				phy->mt76->cap.has_6ghz = true;
				u8p_replace_bits(&eeprom[MT_EE_WIFI_CONF + band],
						 MT_EE_V2_BAND_SEL_6GHZ,
						 MT_EE_WIFI_CONF0_BAND_SEL);
			} else {
				phy->mt76->cap.has_5ghz = true;
				u8p_replace_bits(&eeprom[MT_EE_WIFI_CONF + band],
						 MT_EE_V2_BAND_SEL_5GHZ,
						 MT_EE_WIFI_CONF0_BAND_SEL);
			}

			return;
		default:
			phy->mt76->cap.has_2ghz = true;
			return;
		}
	} else if (val == MT_EE_BAND_SEL_DEFAULT && dev->dbdc_support) {
		val = band ? MT_EE_BAND_SEL_5GHZ : MT_EE_BAND_SEL_2GHZ;
	}

	switch (val) {
	case MT_EE_BAND_SEL_5GHZ:
		phy->mt76->cap.has_5ghz = true;
		break;
	case MT_EE_BAND_SEL_2GHZ:
		phy->mt76->cap.has_2ghz = true;
		break;
	default:
		phy->mt76->cap.has_2ghz = true;
		phy->mt76->cap.has_5ghz = true;
		break;
	}
}

void mt7915_eeprom_parse_hw_cap(struct mt7915_dev *dev,
				struct mt7915_phy *phy)
{
	u8 path, nss, nss_max = 4, *eeprom = dev->mt76.eeprom.data;
	struct mt76_phy *mphy = phy->mt76;
	u8 band = phy->mt76->band_idx;
	int ret;

	if (is_mt7981(&dev->mt76)) {
		ret = mt7915_eeprom_parse_efuse_hw_cap(dev);
		if (ret)
			dev->limited_wtbl_size = true;
	}

	mt7915_eeprom_parse_band_config(phy);

	/* read tx/rx path from eeprom */
	if (is_mt7915(&dev->mt76)) {
		path = FIELD_GET(MT_EE_WIFI_CONF0_TX_PATH,
				 eeprom[MT_EE_WIFI_CONF]);
	} else {
		path = FIELD_GET(MT_EE_WIFI_CONF0_TX_PATH,
				 eeprom[MT_EE_WIFI_CONF + band]);
	}

	if (!path || path > 4)
		path = 4;

	/* read tx/rx stream */
	nss = path;
	if (dev->dbdc_support) {
		if (is_mt7915(&dev->mt76)) {
			path = min_t(u8, path, 2);
			nss = FIELD_GET(MT_EE_WIFI_CONF3_TX_PATH_B0,
					eeprom[MT_EE_WIFI_CONF + 3]);
			if (band)
				nss = FIELD_GET(MT_EE_WIFI_CONF3_TX_PATH_B1,
						eeprom[MT_EE_WIFI_CONF + 3]);
		} else {
			nss = FIELD_GET(MT_EE_WIFI_CONF_STREAM_NUM,
					eeprom[MT_EE_WIFI_CONF + 2 + band]);
		}

		if (!is_mt798x(&dev->mt76))
			nss_max = 2;
	}

	if (!nss)
		nss = nss_max;
	nss = min_t(u8, min_t(u8, nss_max, nss), path);

	mphy->chainmask = BIT(path) - 1;
	if (band && dev->dbdc_support)
		mphy->chainmask <<= dev->chainshift;
	mphy->antenna_mask = BIT(nss) - 1;
	dev->chainmask |= mphy->chainmask;
	dev->chainshift = hweight8(dev->mphy.chainmask);
}

int mt7915_eeprom_init(struct mt7915_dev *dev)
{
	bool bin_file_mode;
	int ret;

	bin_file_mode = mt76_check_bin_file_mode(&dev->mt76);
	if (bin_file_mode) {
		dev->mt76.eeprom.size = mt7915_eeprom_size(dev);
		dev->mt76.eeprom.data = devm_kzalloc(dev->mt76.dev, dev->mt76.eeprom.size,
						     GFP_KERNEL);
		if (!dev->mt76.eeprom.data)
			return -ENOMEM;
		ret = mt7915_eeprom_load_default(dev);
		if (ret)
			return ret;

		ret = mt7915_check_eeprom(dev);
		if (ret)
			return ret;
		dev->eeprom_mode = EEPROM_MODE_BIN;
	} else {
		ret = mt7915_eeprom_load(dev);
	}

	if (ret < 0) {
		if (ret != -EINVAL)
			return ret;

		dev_warn(dev->mt76.dev, "eeprom load fail, use default bin\n");
		dev->eeprom_mode = EEPROM_MODE_DEFAULT_BIN;

		ret = mt7915_eeprom_load_default(dev);
		if (ret)
			return ret;
	}

	mt7915_eeprom_parse_hw_cap(dev, &dev->phy);
	memcpy(dev->mphy.macaddr, dev->mt76.eeprom.data + MT_EE_MAC_ADDR,
	       ETH_ALEN);

	return mt76_eeprom_override(&dev->mphy);
}

int mt7915_eeprom_get_target_power(struct mt7915_dev *dev,
				   struct ieee80211_channel *chan,
				   u8 chain_idx)
{
	u8 *eeprom = dev->mt76.eeprom.data;
	int index, target_power;
	bool tssi_on, is_7976;

	if (chain_idx > 3)
		return -EINVAL;

	tssi_on = mt7915_tssi_enabled(dev, chan->band);
	is_7976 = mt7915_check_adie(dev, false) || is_mt7916(&dev->mt76);

	if (chan->band == NL80211_BAND_2GHZ) {
		if (is_7976) {
			index = MT_EE_TX0_POWER_2G_V2 + chain_idx;
			target_power = eeprom[index];
		} else {
			index = MT_EE_TX0_POWER_2G + chain_idx * 3;
			target_power = eeprom[index];

			if (!tssi_on)
				target_power += eeprom[index + 1];
		}
	} else if (chan->band == NL80211_BAND_5GHZ) {
		int group = mt7915_get_channel_group_5g(chan->hw_value, is_7976);

		if (is_7976) {
			index = MT_EE_TX0_POWER_5G_V2 + chain_idx * 5;
			target_power = eeprom[index + group];
		} else {
			index = MT_EE_TX0_POWER_5G + chain_idx * 12;
			target_power = eeprom[index + group];

			if (!tssi_on)
				target_power += eeprom[index + 8];
		}
	} else {
		int group = mt7915_get_channel_group_6g(chan->hw_value);

		index = MT_EE_TX0_POWER_6G_V2 + chain_idx * 8;
		target_power = is_7976 ? eeprom[index + group] : 0;
	}

	return target_power;
}

s8 mt7915_eeprom_get_power_delta(struct mt7915_dev *dev, int band)
{
	u8 *eeprom = dev->mt76.eeprom.data;
	u32 val, offs;
	s8 delta;
	bool is_7976 = mt7915_check_adie(dev, false) || is_mt7916(&dev->mt76);

	if (band == NL80211_BAND_2GHZ)
		offs = is_7976 ? MT_EE_RATE_DELTA_2G_V2 : MT_EE_RATE_DELTA_2G;
	else if (band == NL80211_BAND_5GHZ)
		offs = is_7976 ? MT_EE_RATE_DELTA_5G_V2 : MT_EE_RATE_DELTA_5G;
	else
		offs = is_7976 ? MT_EE_RATE_DELTA_6G_V2 : 0;

	val = eeprom[offs];

	if (!offs || !(val & MT_EE_RATE_DELTA_EN))
		return 0;

	delta = FIELD_GET(MT_EE_RATE_DELTA_MASK, val);

	return val & MT_EE_RATE_DELTA_SIGN ? delta : -delta;
}

bool
mt7915_eeprom_has_background_radar(struct mt7915_dev *dev)
{
	u8 val, buf[MT7915_EEPROM_BLOCK_SIZE];
	u8 band_sel, tx_path, rx_path;
	int offs = MT_EE_WIFI_CONF + 1;

	switch (mt76_chip(&dev->mt76)) {
	case 0x7915:
		return true;
	case 0x7906:
		/* read efuse to check background radar capability */
		if (mt7915_mcu_get_eeprom(dev, offs, buf))
			break;

		val = buf[offs % MT7915_EEPROM_BLOCK_SIZE];
		band_sel = u8_get_bits(val, MT_EE_WIFI_CONF0_BAND_SEL);
		tx_path = u8_get_bits(val, MT_EE_WIFI_CONF0_TX_PATH);
		rx_path = u8_get_bits(val, MT_EE_WIFI_CONF0_RX_PATH);

		return (band_sel == MT_EE_V2_BAND_SEL_5GHZ &&
			tx_path == rx_path && rx_path == 2);
	case 0x7981:
	case 0x7986:
	default:
		break;
	}

	return false;
}

const u8 mt7915_sku_group_len[] = {
	[SKU_CCK] = 4,
	[SKU_OFDM] = 8,
	[SKU_HT_BW20] = 8,
	[SKU_HT_BW40] = 9,
	[SKU_VHT_BW20] = 12,
	[SKU_VHT_BW40] = 12,
	[SKU_VHT_BW80] = 12,
	[SKU_VHT_BW160] = 12,
	[SKU_HE_RU26] = 12,
	[SKU_HE_RU52] = 12,
	[SKU_HE_RU106] = 12,
	[SKU_HE_RU242] = 12,
	[SKU_HE_RU484] = 12,
	[SKU_HE_RU996] = 12,
	[SKU_HE_RU2x996] = 12
};
