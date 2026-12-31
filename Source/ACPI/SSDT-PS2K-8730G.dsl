/*
 * SSDT-PS2K-8730G (16 Dec 2026): VoodooPS2's "Acer8730G" profile on the Aspire 8730 / 8730G / 8730ZG.
 * The 8730G's keyboard is KBD0 (Linux i8042: "PS/2 Controller [PNP0303:KBD0,PNP0f13:PS2M]", 10 linuxhw probes), not the
 * 5920G's PS2K; its DSDT is "Intel CANTIGA", shared with other Montevina boards, so the profile is chosen by
 * RM,oem-id / RM,oem-table-id here and only the a8730g configs load this table. Only Darwin is answered.
 */
DefinitionBlock ("", "SSDT", 2, "ACER", "PS2K8730", 0x00001000)
{
    External (_SB_.PCI0.LPCB.KBD0, DeviceObj)

    Scope (_SB.PCI0.LPCB.KBD0)
    {
        Method (_DSM, 4, NotSerialized)  // _DSM: Device-Specific Method
        {
            If (!_OSI ("Darwin"))
            {
                Return (Buffer (One) { 0x00 })
            }

            If (!Arg2)
            {
                Return (Buffer (One) { 0x03 })
            }

            Return (Package (0x04)
            {
                "RM,oem-id",
                "ACER",
                "RM,oem-table-id",
                "A8730G"
            })
        }
    }
}
