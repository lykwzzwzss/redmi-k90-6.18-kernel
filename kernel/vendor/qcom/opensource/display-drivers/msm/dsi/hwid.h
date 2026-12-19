#ifndef _MI_HWID_STUB_H_
#define _MI_HWID_STUB_H_

#include <linux/types.h>

/*
 * K90 bring-up stub for the Xiaomi hwid helper. The display driver only uses
 * the country version to choose between the CN and global panel supply nodes;
 * annibale is a CN SKU, so report the CN country version.
 */
enum mi_hw_country_version {
	CountryGlobal = 0,
	CountryCN = 1,
};

static inline uint32_t get_hw_country_version(void)
{
	return CountryCN;
}

#endif /* _MI_HWID_STUB_H_ */
