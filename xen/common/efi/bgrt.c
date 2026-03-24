/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Locating and updating the ACPI Boot Graphics Resource Table (BGRT) ahead of
 * ExitBootServices().
 *
 * This is separate from boot.c because the ACPI and EFI headers conflict with
 * one another.
 */

#include <xen/acpi.h>
#include <xen/efi.h>
#include <xen/init.h>
#include <xen/kernel.h>
#include <xen/string.h>

#include <acpi/actables.h>

/*
 * The table parsing code in drivers/acpi/ can't be used this early, as it
 * needs to map the tables.  At this point they are accessible through the
 * firmware's identity mapping.
 */
struct acpi_table_bgrt *__init efi_find_bgrt(const void **image)
{
    const struct acpi_table_rsdp *rsdp;
    const struct acpi_table_xsdt *xsdt = NULL;
    const struct acpi_table_rsdt *rsdt = NULL;
    unsigned int i, nr;

    if ( efi.acpi20 != EFI_INVALID_TABLE_ADDR )
        rsdp = _p(efi.acpi20);
    else if ( efi.acpi != EFI_INVALID_TABLE_ADDR )
        rsdp = _p(efi.acpi);
    else
        return NULL;

    /* Like acpi_tb_parse_root_table(), prefer the XSDT over the RSDT. */
    if ( rsdp->revision > 1 && rsdp->xsdt_physical_address )
    {
        xsdt = _p(rsdp->xsdt_physical_address);
        if ( memcmp(xsdt->header.signature, ACPI_SIG_XSDT, ACPI_NAME_SIZE) ||
             xsdt->header.length < sizeof(xsdt->header) )
            return NULL;

        nr = (xsdt->header.length - sizeof(xsdt->header)) /
             sizeof(xsdt->table_offset_entry[0]);
    }
    else if ( rsdp->rsdt_physical_address )
    {
        rsdt = _p(rsdp->rsdt_physical_address);
        if ( memcmp(rsdt->header.signature, ACPI_SIG_RSDT, ACPI_NAME_SIZE) ||
             rsdt->header.length < sizeof(rsdt->header) )
            return NULL;

        nr = (rsdt->header.length - sizeof(rsdt->header)) /
             sizeof(rsdt->table_offset_entry[0]);
    }
    else
        return NULL;

    for ( i = 0; i < nr; i++ )
    {
        struct acpi_table_header *hdr = _p(xsdt ? xsdt->table_offset_entry[i]
                                                : rsdt->table_offset_entry[i]);
        struct acpi_table_bgrt *bgrt;

        if ( !hdr || memcmp(hdr->signature, ACPI_SIG_BGRT, ACPI_NAME_SIZE) ||
             hdr->length < sizeof(*bgrt) )
            continue;

        bgrt = container_of(hdr, struct acpi_table_bgrt, header);
        *image = _p(bgrt->image_address);

        return bgrt;
    }

    return NULL;
}

void __init efi_update_bgrt(struct acpi_table_bgrt *bgrt, const void *image)
{
    bgrt->image_address = (unsigned long)image;
    bgrt->header.checksum -= acpi_tb_checksum(ACPI_CAST_PTR(u8, bgrt),
                                              bgrt->header.length);
}

/*
 * Local variables:
 * mode: C
 * c-file-style: "BSD"
 * c-basic-offset: 4
 * indent-tabs-mode: nil
 * End:
 */
