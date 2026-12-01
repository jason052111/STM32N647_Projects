#include "norflash_mx66u1g45g.h"

NORFlash_StatusTypeDef NORFlash_MX66U1G45G_Init(
    NORFlash_ObjectTypeDef *NORFlashObject,
    uint32_t ClockInput,
    uint32_t *ClockRequested)
{
    (void)ClockInput;

    NORFlash_XSPI_ConfigPHYLink(&(NORFlashObject->XSPIObject),
                                NORFlash_PHY_LINK_1S1S1S);

    /* Dedicated 4-byte commands access the full 128 MB without EN4B state. */
    NORFlashObject->XSPIObject.BaseCommand.AddressWidth =
        HAL_XSPI_ADDRESS_32_BITS;

    NORFlashObject->Information.FlashSize = 0x08000000U;
    NORFlashObject->Information.SectorSize = 0x00001000U;
    NORFlashObject->Information.PageSize = 0x00000100U;

    NORFlashObject->Timing.EraseChip = 600000U;
    NORFlashObject->Timing.EraseSector = 2000U;
    NORFlashObject->Timing.ProgramPage = 5U;

    NORFlashObject->Command.MapRead.Command = 0x13U;
    NORFlashObject->Command.MapRead.Dummy = 0U;
    NORFlashObject->Command.MapWrite.Command = 0x12U;
    NORFlashObject->Command.MapWrite.Dummy = 0U;
    NORFlashObject->Command.ProgramPage.Command = 0x12U;
    NORFlashObject->Command.ProgramPage.Dummy = 0U;
    NORFlashObject->Command.EraseSector.Command = 0x21U;
    NORFlashObject->Command.EraseSector.Dummy = 0U;

    if (ClockRequested != NULL)
    {
        /* READ4B (13h) supports up to 66 MHz on MX66U1G45G. */
        *ClockRequested = 50000000U;
    }

    return NORFlash_OK;
}
