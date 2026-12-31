/*
 * SSDT-SENS-8730G: SMC8730G's ACPI device on the Acer Aspire 8730 / 8730G / 8730ZG (MS2255, BigBear2, Phoenix BIOS, ICH9M).
 * Loaded only in the a8730g LAPTOPS configs. v2 (23 Dec 2026): checked against the real DSDT (BIOS 1.13).
 * v3 (23 Dec 2026, first 10.9.5 log): the fan speed never arrived through \_SB.AMW0.FAN1, a second EC region outside EC0. TZS0
 * reads fine through EC0's own region, so the fan and the radios go that way too, and through RBEC when \ECON is 0, as in TZS0.
 *
 *   - TCPU = hotter of the firmware's thermal zones TZS0 / TZS1 (its own _TMP, deci-Kelvin -> C)
 *   - FANS = fan speed, read only: EC 0x95. The firmware's WMI method computes
 *     RPM = 0x78000 / FAN1 (0xFF = stopped); the driver computes 0xF0000 / FANS[0], so FANS[0] = 2 * FAN1.
 *     The other four values are the 5920G's fan levels: unknown here (0xFF), so the driver never takes the fan over.
 *   - WMRA = Wi-Fi / Bluetooth state and switch, the same arguments, bits (EC 0x71 bits 0 / 1) and "is it fitted" tests as the
 *     firmware's own WMI method \_SB.AMW0.WMCA (ids 1 / 2 read, 4 / 5 set). SMC8730G 1.2.3 asks here first.
 *   - ECRB = Ones (no raw EC reads)
 *   - no FANL / FANA / FANW / FANM / RF* / MCHT methods: no fan writes, ever
 * Every method is _OSI("Darwin")-gated through _STA (device absent elsewhere) and CondRefOf on each firmware path.
 */
DefinitionBlock ("", "SSDT", 2, "ACER", "SENS8730", 0x00001000)
{
    External (ECON, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0_, DeviceObj)
    External (_SB_.PCI0.LPCB.EC0_.RAM_, OpRegionObj)
    External (_SB_.PCI0.LPCB.EC0_.BDEV, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0_.BTEN, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0_.WDEV, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0_.WLEN, FieldUnitObj)
    External (RBEC, MethodObj)    // 1 argument
    External (_TZ_.TZS0, ThermalZoneObj)
    External (_TZ_.TZS1, ThermalZoneObj)
    External (_TZ_.TZS0._TMP, MethodObj)
    External (_TZ_.TZS1._TMP, MethodObj)

    Scope (\_SB.PCI0.LPCB.EC0)
    {
        Field (RAM, ByteAcc, Lock, Preserve)
        {
            Offset (0x95), 
            FN87,   8
        }
    }

    Scope (_SB)
    {
        Device (ACSM)
        {
            Name (_HID, "ACSM8730")  // _HID: Hardware ID
            Name (_UID, Zero)  // _UID: Unique ID
            Method (_STA, 0, NotSerialized)  // _STA: Status
            {
                If (_OSI ("Darwin"))
                {
                    Return (0x0B)
                }

                Return (Zero)
            }

            Method (TJMX, 0, NotSerialized)
            {
                Return (0x69)       // Core 2 Duo P8600 (Penryn-3M): Tj max 105 C
            }

            Method (TZC, 1, NotSerialized)      // deci-Kelvin -> C, 0 when out of range
            {
                If (((Arg0 > 0x0AAC) && (Arg0 < 0x0F8C)))      // 0 C < t < 125 C
                {
                    Return (((Arg0 - 0x0AAC) / 0x0A))
                }

                Return (Zero)
            }

            Method (TCPU, 0, Serialized)
            {
                Local0 = Zero
                If (CondRefOf (\_TZ.TZS0._TMP))
                {
                    Local0 = TZC (\_TZ.TZS0._TMP ())
                }

                If (CondRefOf (\_TZ.TZS1._TMP))
                {
                    Local1 = TZC (\_TZ.TZS1._TMP ())
                    If ((Local1 > Local0))
                    {
                        Local0 = Local1
                    }
                }

                Return (Local0)
            }

            Method (FANS, 0, Serialized)
            {
                Name (FBUF, Package (0x05)
                {
                    Zero, 0xFF, 0xFF, 0xFF, 0xFF
                })
                If (\ECON)
                {
                    Local0 = \_SB.PCI0.LPCB.EC0.FN87
                }
                Else
                {
                    Local0 = RBEC (0x95)
                }

                If ((Local0 == 0xFF))
                {
                    Local0 = Zero
                }

                FBUF [Zero] = ((Local0 & 0xFF) << One)
                Return (FBUF)
            }

            Method (WMRA, 3, Serialized)        // instance, method id, 32-bit argument (as WMCA)
            {
                If (((Arg1 == 0x01) || (Arg1 == 0x02)))
                {
                    If (\ECON)
                    {
                        If ((Arg1 == 0x01))
                        {
                            Return (\_SB.PCI0.LPCB.EC0.WLEN)
                        }

                        Return (\_SB.PCI0.LPCB.EC0.BTEN)
                    }

                    Local0 = RBEC (0x71)
                    If ((Arg1 == 0x02))
                    {
                        Local0 >>= One
                    }

                    Return ((Local0 & One))
                }

                If (\ECON)
                {
                    Local0 = (DerefOf (Arg2 [Zero]) != Zero)
                    If (Local0)
                    {
                        Local0 = One
                    }

                    If (((Arg1 == 0x04) && \_SB.PCI0.LPCB.EC0.WDEV))
                    {
                        \_SB.PCI0.LPCB.EC0.WLEN = Local0
                        Return (Zero)
                    }

                    If (((Arg1 == 0x05) && \_SB.PCI0.LPCB.EC0.BDEV))
                    {
                        \_SB.PCI0.LPCB.EC0.BTEN = Local0
                        Return (Zero)
                    }
                }

                Return (Ones)
            }

            Method (ECRB, 1, NotSerialized)
            {
                Return (Ones)       // no raw EC reads on the 8730G
            }
        }
    }
}
