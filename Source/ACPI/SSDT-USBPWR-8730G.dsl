/*
 * Acer Aspire 8730 / 8730G / 8730ZG - USB port power budget (a8730g-33, 24 Dec 2026).
 * SSDT-USBPWR-EH of the 5920G with this laptop's controller names; same values, same method, see that file for the sources.
 *   AAPL,current-available        1200  per-port ceiling incl. the 500 mA base
 *   AAPL,current-extra             700  extra pool above 500 mA, per root hub
 *   AAPL,current-in-sleep            0
 *   AAPL,max-port-current-in-sleep 500  no extra in sleep (macOS alone uses 1000 / 500 here, seen in the 23 Dec log)
 *   AAPL,current-extra-in-sleep      0
 * DSDT BIOS 1.13: USB0 1D,0 / USB1 1D,1 / USB2 1D,2 / USBR 1D,3 / EHC1 1D,7 / USB3 1A,0 / USB4 1A,1 / USB5 1A,2 / EHC2 1A,7, none
 * has a _DSM. EHC1 / EHC2 are EH01 / EH02 in every a8730g config that loads this table.
 * No _PRW, _PSW, GPE, EC or SMI: nothing here can wake or hold the machine awake.
 * Compile with: iasl -oE, then strip External opcodes.
 */
DefinitionBlock ("", "SSDT", 2, "ACER", "USBP8730", 0x00001000)
{
    External (\_SB.PCI0.EH01, DeviceObj)
    External (\_SB.PCI0.EH02, DeviceObj)
    External (\_SB.PCI0.USB0, DeviceObj)
    External (\_SB.PCI0.USB1, DeviceObj)
    External (\_SB.PCI0.USB2, DeviceObj)
    External (\_SB.PCI0.USBR, DeviceObj)
    External (\_SB.PCI0.USB3, DeviceObj)
    External (\_SB.PCI0.USB4, DeviceObj)
    External (\_SB.PCI0.USB5, DeviceObj)

    Method (\UPWR, 2, NotSerialized)    // Arg0 = _DSM UUID, Arg1 = _DSM function index
    {
        If (LNot (_OSI ("Darwin")))
        {
            Return (Buffer (One) { 0x00 })
        }
        If (LNotEqual (Arg0, ToUUID ("a0b5b7c6-1318-441c-b0c9-fe695eaf949b")))   // Apple device-properties UUID only
        {
            Return (Buffer (One) { 0x00 })
        }
        If (LEqual (Arg1, Zero))
        {
            Return (Buffer (One) { 0x03 })
        }
        Return (Package (0x0A)
        {
            "AAPL,current-available",        0x04B0,
            "AAPL,current-extra",            0x02BC,
            "AAPL,current-in-sleep",         Zero,
            "AAPL,max-port-current-in-sleep", 0x01F4,
            "AAPL,current-extra-in-sleep",   Zero
        })
    }

    Scope (\_SB.PCI0.EH01) { Method (_DSM, 4, NotSerialized) { Return (\UPWR (Arg0, Arg2)) } }
    Scope (\_SB.PCI0.EH02) { Method (_DSM, 4, NotSerialized) { Return (\UPWR (Arg0, Arg2)) } }
    Scope (\_SB.PCI0.USB0) { Method (_DSM, 4, NotSerialized) { Return (\UPWR (Arg0, Arg2)) } }
    Scope (\_SB.PCI0.USB1) { Method (_DSM, 4, NotSerialized) { Return (\UPWR (Arg0, Arg2)) } }
    Scope (\_SB.PCI0.USB2) { Method (_DSM, 4, NotSerialized) { Return (\UPWR (Arg0, Arg2)) } }
    Scope (\_SB.PCI0.USBR) { Method (_DSM, 4, NotSerialized) { Return (\UPWR (Arg0, Arg2)) } }
    Scope (\_SB.PCI0.USB3) { Method (_DSM, 4, NotSerialized) { Return (\UPWR (Arg0, Arg2)) } }
    Scope (\_SB.PCI0.USB4) { Method (_DSM, 4, NotSerialized) { Return (\UPWR (Arg0, Arg2)) } }
    Scope (\_SB.PCI0.USB5) { Method (_DSM, 4, NotSerialized) { Return (\UPWR (Arg0, Arg2)) } }
}
