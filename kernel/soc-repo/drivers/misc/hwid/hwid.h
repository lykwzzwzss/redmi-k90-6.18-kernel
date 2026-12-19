/* SPDX-License-Identifier: GPL-2.0 */
/* K90 vendor-side hwid API header; backend is k90/stubs/hwid.c. */
#ifndef __SOC_REPO_HWID_H
#define __SOC_REPO_HWID_H

/*
 * Country codes returned by get_hw_country_version(). Values match the
 * original Xiaomi hwid ABI used by wcd939x-i2c (CountryGlobal=1,
 * CountryIndia=2; verified against the stock wcd_usbss_i2c.ko).
 */
enum hw_country_version {
	CountryCN = 0,
	CountryGlobal = 1,
	CountryIndia = 2,
	CountryJapan = 3,
	CountryIDMax = 4,
};

int get_hw_build_adc(void);
int get_hw_country_version(void);
int get_hw_id_value(void);
int get_hw_project_adc(void);
int get_hw_version_build(void);
int get_hw_version_major(void);
int get_hw_version_minor(void);
int get_hw_version_platform(void);
const char *product_name_get(void);

#endif /* __SOC_REPO_HWID_H */
