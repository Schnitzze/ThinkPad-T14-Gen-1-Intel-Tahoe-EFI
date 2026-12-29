/*
 * ThinkPad T14 Gen 1: macOS never calls _SI._SST after wake, so the power light and
 * lid dot keep pulsing. Needs the _WAK -> ZWAK rename (DSDT, OpenCore ACPI > Patch).
 * If the rename didn't match, nothing is defined here and the original _WAK stays.
 */
DefinitionBlock ("", "SSDT", 2, "T14G1", "WAKELED", 0x00000000)
{
    External (ZWAK, MethodObj)          // 1 argument, the firmware's own _WAK
    External (_SI_._SST, MethodObj)     // 1 argument

    If (CondRefOf (\ZWAK))
    {
        Method (_WAK, 1, Serialized)
        {
            Local0 = ZWAK (Arg0)
            If (_OSI ("Darwin"))
            {
                If (((Arg0 == 0x03) && CondRefOf (\_SI._SST)))
                {
                    \_SI._SST (One)     // "working": light on, solid
                }
            }

            Return (Local0)
        }
    }
}
