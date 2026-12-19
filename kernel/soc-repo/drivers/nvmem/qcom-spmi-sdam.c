// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) 2017, 2020-2021, The Linux Foundation. All rights reserved.
 */

#include <linux/device.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/nvmem-provider.h>
#include <linux/platform_device.h>
#include <linux/regmap.h>
#include <linux/slab.h>

#define SDAM_MEM_START			0x40
#define REGISTER_MAP_ID			0x40
#define REGISTER_MAP_VERSION		0x41
#define SDAM_SIZE			0x44
#define SDAM_PBS_TRIG_SET		0xE5
#define SDAM_PBS_TRIG_CLR		0xE6

struct sdam_chip {
	struct regmap			*regmap;
	struct nvmem_config		sdam_config;
	struct nvmem_cell_info		*cells;
	int				ncells;
	unsigned int			base;
	unsigned int			size;
};

/* read only register offsets */
static const u8 sdam_ro_map[] = {
	REGISTER_MAP_ID,
	REGISTER_MAP_VERSION,
	SDAM_SIZE
};

static bool sdam_is_valid(struct sdam_chip *sdam, unsigned int offset,
				size_t len)
{
	unsigned int sdam_mem_end = SDAM_MEM_START + sdam->size - 1;

	if (!len)
		return false;

	if (offset >= SDAM_MEM_START && offset <= sdam_mem_end
				&& (offset + len - 1) <= sdam_mem_end)
		return true;
	else if ((offset == SDAM_PBS_TRIG_SET || offset == SDAM_PBS_TRIG_CLR)
				&& (len == 1))
		return true;

	return false;
}

static bool sdam_is_ro(unsigned int offset, size_t len)
{
	int i;

	for (i = 0; i < ARRAY_SIZE(sdam_ro_map); i++)
		if (offset <= sdam_ro_map[i] && (offset + len) > sdam_ro_map[i])
			return true;

	return false;
}

static int sdam_read(void *priv, unsigned int offset, void *val,
				size_t bytes)
{
	struct sdam_chip *sdam = priv;
	struct device *dev = sdam->sdam_config.dev;
	int rc;

	if (!sdam_is_valid(sdam, offset, bytes)) {
		dev_err(dev, "Invalid SDAM offset %#x len=%zd\n",
			offset, bytes);
		return -EINVAL;
	}

	rc = regmap_bulk_read(sdam->regmap, sdam->base + offset, val, bytes);
	if (rc < 0)
		dev_err(dev, "Failed to read SDAM offset %#x len=%zd, rc=%d\n",
						offset, bytes, rc);

	return rc;
}

static int sdam_write(void *priv, unsigned int offset, void *val,
				size_t bytes)
{
	struct sdam_chip *sdam = priv;
	struct device *dev = sdam->sdam_config.dev;
	int rc;

	if (!sdam_is_valid(sdam, offset, bytes)) {
		dev_err(dev, "Invalid SDAM offset %#x len=%zd\n",
			offset, bytes);
		return -EINVAL;
	}

	if (sdam_is_ro(offset, bytes)) {
		dev_err(dev, "Invalid write offset %#x len=%zd\n",
			offset, bytes);
		return -EINVAL;
	}

	rc = regmap_bulk_write(sdam->regmap, sdam->base + offset, val, bytes);
	if (rc < 0)
		dev_err(dev, "Failed to write SDAM offset %#x len=%zd, rc=%d\n",
						offset, bytes, rc);

	return rc;
}

/*
 * The stock annibale DT describes the SDAM cells using the legacy OF child
 * syntax.  The 6.18 nvmem core rejects the whole SDAM device when one child
 * has an out-of-range bit range, which also prevents the sibling ocp-log cell
 * from being registered.  Parse the children ourselves, repair the invalid
 * bit range, and hand the resulting array to nvmem_register through
 * nvmem_config.cells.  This keeps the whole SDAM provider, and therefore
 * ocp-log@76, available.
 *
 * nvmem_add_one_cell() would be the natural API here, but it is not in the
 * GKI export table for this kernel so modules cannot link against it.
 */
static int sdam_parse_legacy_cells(struct sdam_chip *sdam)
{
	struct device *dev = sdam->sdam_config.dev;
	struct device_node *child;
	int ncells = 0, i = 0;

	if (!sdam->sdam_config.of_node)
		return 0;

	for_each_child_of_node(sdam->sdam_config.of_node, child) {
		if (of_get_property(child, "reg", NULL))
			ncells++;
	}

	if (!ncells)
		return 0;

	sdam->cells = devm_kcalloc(dev, ncells, sizeof(*sdam->cells),
				   GFP_KERNEL);
	if (!sdam->cells)
		return -ENOMEM;

	for_each_child_of_node(sdam->sdam_config.of_node, child) {
		struct nvmem_cell_info *info = &sdam->cells[i];
		const __be32 *addr;
		unsigned int total_bits;
		u32 bit_offset, nbits;
		int len;

		addr = of_get_property(child, "reg", &len);
		if (!addr)
			continue;
		if (len < 2 * sizeof(u32)) {
			dev_warn(dev, "nvmem: invalid reg on %pOF, skipping\n",
				 child);
			continue;
		}

		info->offset = be32_to_cpup(addr++);
		info->bytes = be32_to_cpup(addr);

		addr = of_get_property(child, "bits", &len);
		if (addr && len == (2 * sizeof(u32))) {
			bit_offset = be32_to_cpup(addr++);
			nbits = be32_to_cpup(addr);
			total_bits = info->bytes * BITS_PER_BYTE;

			if (!nbits || bit_offset >= total_bits) {
				dev_warn(dev,
					 "nvmem: invalid bits on %pOF (bit_offset=%u, nbits=%u), skipping\n",
					 child, bit_offset, nbits);
				continue;
			}

			if (nbits > total_bits - bit_offset) {
				unsigned int clamped = total_bits - bit_offset;

				dev_warn(dev,
					 "nvmem: invalid bits on %pOF (bit_offset=%u, nbits=%u, bytes=%u); clamping nbits to %u\n",
					 child, bit_offset, nbits, info->bytes,
					 clamped);
				nbits = clamped;
			}

			info->bit_offset = bit_offset;
			info->nbits = nbits;
		}

		info->name = kasprintf(GFP_KERNEL, "%pOFn", child);
		if (!info->name)
			goto err;

		info->np = of_node_get(child);
		i++;
	}

	sdam->ncells = i;
	return 0;

err:
	sdam->ncells = i;
	while (i--) {
		kfree(sdam->cells[i].name);
		of_node_put(sdam->cells[i].np);
	}
	return -ENOMEM;
}

static void sdam_free_cell_names(struct sdam_chip *sdam)
{
	int i;

	for (i = 0; i < sdam->ncells; i++) {
		kfree(sdam->cells[i].name);
		sdam->cells[i].name = NULL;
	}
}

static void sdam_transfer_cell_nodes(struct sdam_chip *sdam)
{
	int i;

	/* The nvmem core now owns these references on successful register. */
	for (i = 0; i < sdam->ncells; i++)
		sdam->cells[i].np = NULL;
}

static int sdam_probe(struct platform_device *pdev)
{
	struct sdam_chip *sdam;
	struct nvmem_device *nvmem;
	unsigned int val;
	int rc;

	sdam = devm_kzalloc(&pdev->dev, sizeof(*sdam), GFP_KERNEL);
	if (!sdam)
		return -ENOMEM;

	sdam->regmap = dev_get_regmap(pdev->dev.parent, NULL);
	if (!sdam->regmap) {
		dev_err(&pdev->dev, "Failed to get regmap handle\n");
		return -ENXIO;
	}

	rc = of_property_read_u32(pdev->dev.of_node, "reg", &sdam->base);
	if (rc < 0) {
		dev_err(&pdev->dev, "Failed to get SDAM base, rc=%d\n", rc);
		return -EINVAL;
	}

	rc = regmap_read(sdam->regmap, sdam->base + SDAM_SIZE, &val);
	if (rc < 0) {
		dev_err(&pdev->dev, "Failed to read SDAM_SIZE rc=%d\n", rc);
		return -EINVAL;
	}
	sdam->size = val * 32;

	sdam->sdam_config.dev = &pdev->dev;
	sdam->sdam_config.name = "spmi_sdam";
	sdam->sdam_config.id = NVMEM_DEVID_AUTO;
	sdam->sdam_config.owner = THIS_MODULE;
	sdam->sdam_config.add_legacy_fixed_of_cells = false;
	sdam->sdam_config.of_node = pdev->dev.of_node;
	sdam->sdam_config.stride = 1;
	sdam->sdam_config.word_size = 1;
	sdam->sdam_config.reg_read = sdam_read;
	sdam->sdam_config.reg_write = sdam_write;
	sdam->sdam_config.priv = sdam;

	rc = sdam_parse_legacy_cells(sdam);
	if (rc) {
		dev_err(&pdev->dev, "Failed to parse SDAM nvmem cells rc=%d\n",
			rc);
		return rc;
	}
	sdam->sdam_config.cells = sdam->cells;
	sdam->sdam_config.ncells = sdam->ncells;

	nvmem = devm_nvmem_register(&pdev->dev, &sdam->sdam_config);
	if (IS_ERR(nvmem)) {
		/*
		 * nvmem_register() may already have consumed some of the node
		 * references while adding cells, so only drop our names here.
		 * A probe failure at this point is an OOM/device_add error.
		 */
		sdam_free_cell_names(sdam);
		dev_err(&pdev->dev,
			"Failed to register SDAM nvmem device rc=%ld\n",
			PTR_ERR(nvmem));
		return -ENXIO;
	}
	sdam_free_cell_names(sdam);
	sdam_transfer_cell_nodes(sdam);

	dev_dbg(&pdev->dev,
		"SDAM base=%#x size=%u registered successfully\n",
		sdam->base, sdam->size);

	return 0;
}

static const struct of_device_id sdam_match_table[] = {
	{ .compatible = "qcom,spmi-sdam" },
	{},
};
MODULE_DEVICE_TABLE(of, sdam_match_table);

static struct platform_driver sdam_driver = {
	.driver = {
		.name = "qcom,spmi-sdam",
		.of_match_table = sdam_match_table,
	},
	.probe		= sdam_probe,
};
module_platform_driver(sdam_driver);

MODULE_DESCRIPTION("QCOM SPMI SDAM driver");
MODULE_LICENSE("GPL v2");
