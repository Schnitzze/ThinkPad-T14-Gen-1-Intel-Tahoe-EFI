// Used by TBPowerSwitch.kext with "Thunderbolt BIOS Assist Mode" enabled: after a plug-in the chip has power but stays
// silent until it gets the "system is up" message. This sends the firmware's own message (_GPE.OSUP).
DefinitionBlock ("", "SSDT", 2, "T14", "TBSWITCH", 0x00000002)
{
    External (_SB_.PCI0.RP05, DeviceObj)
    External (_GPE.OSUP, MethodObj)
    External (MMTB, MethodObj)
    External (RPS0, FieldUnitObj)
    External (RPT0, FieldUnitObj)

    Scope (\_SB.PCI0.RP05)
    {
        Method (TBOS, 0, Serialized)
        {
            Return (\_GPE.OSUP (\MMTB (\RPS0, \RPT0), Zero))
        }
    }
}
