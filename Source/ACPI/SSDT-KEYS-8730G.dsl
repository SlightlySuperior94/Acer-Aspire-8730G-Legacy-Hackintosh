/*
 * SSDT-KEYS-8730G (23 Dec 2026): the Aspire 8730G's own buttons, from its real DSDT (BIOS 1.13, 43,793 bytes).
 * The EC switches Wi-Fi / Bluetooth itself, then raises query 0x10 / 0x23. The firmware's handlers only pass that on after
 * Windows' Launch Manager has switched its events on. The config renames them (_Qxx -> XQxx, DSDT only);
 * these run the firmware's own code and then, on macOS, send the Acer WMI event SMC8730G listens for (it reads the state).
 * Brightness: with OSYS = 2006 (SSDT-XOSI) the firmware leaves the panel to the OS (_REG clears BNEN, so \BCEN = 0) and _Q1C /
 * _Q1D notify the LCD device, which nothing in macOS answers. VoodooPS2 takes KBD0 notifications 0x04xx = make and break of
 * key e0 xx; e0 06 / e0 05 are its brightness up / down keys. With \BCEN = 1 the firmware's own path runs, unchanged.
 * No EC or CMOS access here. Other systems get exactly the firmware's behaviour.
 */
DefinitionBlock ("", "SSDT", 2, "ACER", "KEYS8730", 0x00001000)
{
    External (BCEN, IntObj)
    External (_SB_.AMW0, DeviceObj)
    External (_SB_.PCI0.LPCB.EC0_, DeviceObj)
    External (_SB_.PCI0.LPCB.KBD0, DeviceObj)
    External (_SB_.PCI0.LPCB.EC0_.XQ10, MethodObj)    // 0 arguments
    External (_SB_.PCI0.LPCB.EC0_.XQ1C, MethodObj)    // 0 arguments
    External (_SB_.PCI0.LPCB.EC0_.XQ1D, MethodObj)    // 0 arguments
    External (_SB_.PCI0.LPCB.EC0_.XQ23, MethodObj)    // 0 arguments

    Scope (\_SB.PCI0.LPCB.EC0)
    {
        Method (KEVT, 0, NotSerialized)
        {
            If (_OSI ("Darwin"))
            {
                Notify (\_SB.AMW0, 0xB2)
            }
        }

        Method (_Q10, 0, NotSerialized)  // Wi-Fi button
        {
            XQ10 ()
            KEVT ()
        }

        Method (_Q23, 0, NotSerialized)  // Bluetooth button
        {
            XQ23 ()
            KEVT ()
        }

        Method (_Q1C, 0, NotSerialized)  // brightness up
        {
            If ((_OSI ("Darwin") && !\BCEN))
            {
                Notify (\_SB.PCI0.LPCB.KBD0, 0x0406)
            }
            Else
            {
                XQ1C ()
            }
        }

        Method (_Q1D, 0, NotSerialized)  // brightness down
        {
            If ((_OSI ("Darwin") && !\BCEN))
            {
                Notify (\_SB.PCI0.LPCB.KBD0, 0x0405)
            }
            Else
            {
                XQ1D ()
            }
        }
    }
}
