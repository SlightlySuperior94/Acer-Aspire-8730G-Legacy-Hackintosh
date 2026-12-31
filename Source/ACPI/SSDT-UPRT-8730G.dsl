/*
 * SSDT-UPRT-8730G - Acer Aspire 8730G (MS2255, ICH9M): the USB ports the firmware's tables leave out. macOS only.
 *
 * a8730g-45 (30 Dec 2026). The DSDT names one port on each of six root hubs (USBT, USFP, UCCD, TV3G) and none on USB0 and
 * USB1. This table adds the others with a plain "connectable, type A" _UPC, so OS X 10.11 and later, which builds its port
 * list from ACPI, has every port. From the owner's main chat (27 Dec, SSDT-UPRT-8730G rev 1, live on the laptop's 10.9.5 with
 * working sleep, wake and hibernation). What it was written for, the El Capitan installer losing its USB stick, is not proven.
 *
 * Rev 2 = rev 1 with an _STA on every device it adds: present under macOS only (_OSI "Darwin"), absent elsewhere, so
 * Windows and Linux see the firmware's tables as they are. Same ports, same addresses, same _UPC.
 *
 * Needs the EHC1 -> EH01 and EHC2 -> EH02 renames of the 8730G configs (the same configs carry both).
 * Ports: USB2 1; USB3 / USB4 / USB5 2; EH01 1-5; EH02 2, 4, 6; USB0 and USB1 get a root hub with ports 1 and 2.
 * No port of this table has an address the firmware's own port on that hub has.
 */
DefinitionBlock ("", "SSDT", 2, "ACER", "UPRT8730", 0x00000002)
{
    External (_SB_.PCI0.EH01.RHUB, DeviceObj)
    External (_SB_.PCI0.EH02.RHUB, DeviceObj)
    External (_SB_.PCI0.USB0, DeviceObj)
    External (_SB_.PCI0.USB1, DeviceObj)
    External (_SB_.PCI0.USB2.RHUB, DeviceObj)
    External (_SB_.PCI0.USB3.RHUB, DeviceObj)
    External (_SB_.PCI0.USB4.RHUB, DeviceObj)
    External (_SB_.PCI0.USB5.RHUB, DeviceObj)

    Scope (\_SB.PCI0.USB2.RHUB)
    {
        Device (XP01)
        {
            Name (_ADR, One)
            Method (_STA, 0, NotSerialized)
            {
                If (_OSI ("Darwin"))
                {
                    Return (0x0F)
                }

                Return (Zero)
            }
            Name (_UPC, Package (0x04)
            {
                0xFF, 
                Zero, 
                Zero, 
                Zero
            })
        }
    }

    Scope (\_SB.PCI0.USB3.RHUB)
    {
        Device (XP02)
        {
            Name (_ADR, 0x02)
            Method (_STA, 0, NotSerialized)
            {
                If (_OSI ("Darwin"))
                {
                    Return (0x0F)
                }

                Return (Zero)
            }
            Name (_UPC, Package (0x04)
            {
                0xFF, 
                Zero, 
                Zero, 
                Zero
            })
        }
    }

    Scope (\_SB.PCI0.USB4.RHUB)
    {
        Device (XP02)
        {
            Name (_ADR, 0x02)
            Method (_STA, 0, NotSerialized)
            {
                If (_OSI ("Darwin"))
                {
                    Return (0x0F)
                }

                Return (Zero)
            }
            Name (_UPC, Package (0x04)
            {
                0xFF, 
                Zero, 
                Zero, 
                Zero
            })
        }
    }

    Scope (\_SB.PCI0.USB5.RHUB)
    {
        Device (XP02)
        {
            Name (_ADR, 0x02)
            Method (_STA, 0, NotSerialized)
            {
                If (_OSI ("Darwin"))
                {
                    Return (0x0F)
                }

                Return (Zero)
            }
            Name (_UPC, Package (0x04)
            {
                0xFF, 
                Zero, 
                Zero, 
                Zero
            })
        }
    }

    Scope (\_SB.PCI0.EH01.RHUB)
    {
        Device (XP01)
        {
            Name (_ADR, One)
            Method (_STA, 0, NotSerialized)
            {
                If (_OSI ("Darwin"))
                {
                    Return (0x0F)
                }

                Return (Zero)
            }
            Name (_UPC, Package (0x04)
            {
                0xFF, 
                Zero, 
                Zero, 
                Zero
            })
        }

        Device (XP02)
        {
            Name (_ADR, 0x02)
            Method (_STA, 0, NotSerialized)
            {
                If (_OSI ("Darwin"))
                {
                    Return (0x0F)
                }

                Return (Zero)
            }
            Name (_UPC, Package (0x04)
            {
                0xFF, 
                Zero, 
                Zero, 
                Zero
            })
        }

        Device (XP03)
        {
            Name (_ADR, 0x03)
            Method (_STA, 0, NotSerialized)
            {
                If (_OSI ("Darwin"))
                {
                    Return (0x0F)
                }

                Return (Zero)
            }
            Name (_UPC, Package (0x04)
            {
                0xFF, 
                Zero, 
                Zero, 
                Zero
            })
        }

        Device (XP04)
        {
            Name (_ADR, 0x04)
            Method (_STA, 0, NotSerialized)
            {
                If (_OSI ("Darwin"))
                {
                    Return (0x0F)
                }

                Return (Zero)
            }
            Name (_UPC, Package (0x04)
            {
                0xFF, 
                Zero, 
                Zero, 
                Zero
            })
        }

        Device (XP05)
        {
            Name (_ADR, 0x05)
            Method (_STA, 0, NotSerialized)
            {
                If (_OSI ("Darwin"))
                {
                    Return (0x0F)
                }

                Return (Zero)
            }
            Name (_UPC, Package (0x04)
            {
                0xFF, 
                Zero, 
                Zero, 
                Zero
            })
        }
    }

    Scope (\_SB.PCI0.EH02.RHUB)
    {
        Device (XP02)
        {
            Name (_ADR, 0x02)
            Method (_STA, 0, NotSerialized)
            {
                If (_OSI ("Darwin"))
                {
                    Return (0x0F)
                }

                Return (Zero)
            }
            Name (_UPC, Package (0x04)
            {
                0xFF, 
                Zero, 
                Zero, 
                Zero
            })
        }

        Device (XP04)
        {
            Name (_ADR, 0x04)
            Method (_STA, 0, NotSerialized)
            {
                If (_OSI ("Darwin"))
                {
                    Return (0x0F)
                }

                Return (Zero)
            }
            Name (_UPC, Package (0x04)
            {
                0xFF, 
                Zero, 
                Zero, 
                Zero
            })
        }

        Device (XP06)
        {
            Name (_ADR, 0x06)
            Method (_STA, 0, NotSerialized)
            {
                If (_OSI ("Darwin"))
                {
                    Return (0x0F)
                }

                Return (Zero)
            }
            Name (_UPC, Package (0x04)
            {
                0xFF, 
                Zero, 
                Zero, 
                Zero
            })
        }
    }

    Scope (\_SB.PCI0.USB0)
    {
        Device (RHUB)
        {
            Name (_ADR, Zero)
            Method (_STA, 0, NotSerialized)
            {
                If (_OSI ("Darwin"))
                {
                    Return (0x0F)
                }

                Return (Zero)
            }
            Device (XP01)
            {
                Name (_ADR, One)
                Method (_STA, 0, NotSerialized)
                {
                    If (_OSI ("Darwin"))
                    {
                        Return (0x0F)
                    }

                    Return (Zero)
                }
                Name (_UPC, Package (0x04)
                {
                    0xFF, 
                    Zero, 
                    Zero, 
                    Zero
                })
            }

            Device (XP02)
            {
                Name (_ADR, 0x02)
                Method (_STA, 0, NotSerialized)
                {
                    If (_OSI ("Darwin"))
                    {
                        Return (0x0F)
                    }

                    Return (Zero)
                }
                Name (_UPC, Package (0x04)
                {
                    0xFF, 
                    Zero, 
                    Zero, 
                    Zero
                })
            }
        }
    }

    Scope (\_SB.PCI0.USB1)
    {
        Device (RHUB)
        {
            Name (_ADR, Zero)
            Method (_STA, 0, NotSerialized)
            {
                If (_OSI ("Darwin"))
                {
                    Return (0x0F)
                }

                Return (Zero)
            }
            Device (XP01)
            {
                Name (_ADR, One)
                Method (_STA, 0, NotSerialized)
                {
                    If (_OSI ("Darwin"))
                    {
                        Return (0x0F)
                    }

                    Return (Zero)
                }
                Name (_UPC, Package (0x04)
                {
                    0xFF, 
                    Zero, 
                    Zero, 
                    Zero
                })
            }

            Device (XP02)
            {
                Name (_ADR, 0x02)
                Method (_STA, 0, NotSerialized)
                {
                    If (_OSI ("Darwin"))
                    {
                        Return (0x0F)
                    }

                    Return (Zero)
                }
                Name (_UPC, Package (0x04)
                {
                    0xFF, 
                    Zero, 
                    Zero, 
                    Zero
                })
            }
        }
    }
}

