/*
 * SSDT-HPET-8730G (23 Dec 2026): Aspire 8730G (subsystem 1025:017e, BIOS V1.13) - HPET with IRQs, macOS only.
 * Its DSDT HPET (\_SB.PCI0.LPCB.HPET) declares no IRQ, so OS X picks its own from the timer block: 20, 21, 11 and 22,
 * edge triggered (IOInterruptSpecifiers in the owner's first 10.9.5 log). 20 (0x14) is the line of the whole
 * 00:1A USB group (camera, TV tuner, fingerprint reader) and 21 (0x15) the line of HDEF: neither got its interrupt,
 * AppleUSBEHCI logged "unable to get filterInterruptEventSource" and AppleHDAController never registered its codecs.
 * 24 Dec 2026: ICH9 has four timers. With only 0 and 8 here AppleHPET still chose 11 and 20 for timers 2 and 3 (second
 * log: 2, 8, 11, 20), so the 00:1A group stayed dead. All four are given now; 12 is the trackpad's, so the fourth is 15.
 * HPET gets IRQ 0, 8, 11 and 15; RTC (IRQ 8) and TIMR (IRQ 0) give theirs up, as on the 5920G and the Inspiron 1525.
 * The config renames _CRS to XCRS in those three devices only (ACPI > Patch with Base). Windows and Linux get XCRS,
 * the firmware's own resources. HPET keeps its firmware _STA: the address below is the one HPAS = 0 selects.
 */
DefinitionBlock ("", "SSDT", 2, "ACER87", "HPET8730", 0x00002000)
{
    External (_SB_.PCI0.LPCB.HPET, DeviceObj)
    External (_SB_.PCI0.LPCB.HPET.XCRS, MethodObj)
    External (_SB_.PCI0.LPCB.RTC_, DeviceObj)
    External (_SB_.PCI0.LPCB.RTC_.XCRS, BuffObj)
    External (_SB_.PCI0.LPCB.TIMR, DeviceObj)
    External (_SB_.PCI0.LPCB.TIMR.XCRS, BuffObj)

    Scope (\_SB.PCI0.LPCB.HPET)
    {
        Method (_CRS, 0, Serialized)
        {
            If (_OSI ("Darwin"))
            {
                Return (ResourceTemplate ()
                {
                    IRQNoFlags () {0, 8, 11, 15}
                    Memory32Fixed (ReadOnly, 0xFED00000, 0x00000400, )
                })
            }
            Return (\_SB.PCI0.LPCB.HPET.XCRS ())
        }
    }

    Scope (\_SB.PCI0.LPCB.RTC)
    {
        Method (_CRS, 0, Serialized)
        {
            If (_OSI ("Darwin"))
            {
                Return (ResourceTemplate ()
                {
                    IO (Decode16, 0x0070, 0x0070, 0x01, 0x02, )
                })
            }
            Return (\_SB.PCI0.LPCB.RTC.XCRS)
        }
    }

    Scope (\_SB.PCI0.LPCB.TIMR)
    {
        Method (_CRS, 0, Serialized)
        {
            If (_OSI ("Darwin"))
            {
                Return (ResourceTemplate ()
                {
                    IO (Decode16, 0x0040, 0x0040, 0x01, 0x04, )
                    IO (Decode16, 0x0050, 0x0050, 0x10, 0x04, )
                })
            }
            Return (\_SB.PCI0.LPCB.TIMR.XCRS)
        }
    }
}
