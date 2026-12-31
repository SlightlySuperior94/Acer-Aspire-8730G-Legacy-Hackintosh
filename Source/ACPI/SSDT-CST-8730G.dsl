/*
 * SSDT-CST-8730G (a8730g-30, 24 Dec 2026): the processor idle states of the Aspire 8730 / 8730G for macOS.
 *
 * The firmware loads its _CST table (PmRef Cpu0Cst) when the system calls _PDC. On mains power it gives C1 and MWAIT 0x30 (C4)
 * written as Type 2, on battery C1, C2 and MWAIT 0x50 written as Type 3. Apple's ACPI_SMC_PlatformPlugin (pushCPU_CSTData) reads
 * Type as the C-state number, so C4 is never entered: perf log of 23 Dec 2026, 10.9.5: HPET timer 0 re-armed in 0 of 149 samples,
 * IDA 0 s, idle 52-57 C. The same fault as on the 5920G, where SSDT-CpuPm-5i (Type 4) fixed it (idle 67 C to 37 C, measured).
 *
 * The config pairs this table with one patch in the firmware's own CpuPm table (And (CFGD, 0xF0) to And (CFGD, 0x00), 2 hits):
 * the firmware then no longer loads its _CST, but still its P-states (_PSS, _PCT, _PPC, _PSD), whatever processor is fitted.
 * macOS gets C1, C2 and C4, C4 only where the firmware says the processor has it (CFGD 0x80).
 * Every other system gets XCST: the firmware's own method, word for word (BIOS 1.13, disassembled from the image).
 * C4 stops the local APIC timer: macOS then wakes by the HPET, so SSDT-HPET-8730G and its patches have to be on too.
 * No External opcode in the .aml (tools/_xfer round note): the old ACPI interpreters do not know it.
 */
DefinitionBlock ("", "SSDT", 1, "ACER", "Cst8730", 0x00001000)
{
    External (\_PR.CPU0, ProcessorObj)
    External (\_PR.CPU1, ProcessorObj)
    External (\_PR.CPU2, ProcessorObj)
    External (\_PR.CPU3, ProcessorObj)
    External (CFGD, UnknownObj)
    External (PDC0, UnknownObj)
    External (PWRS, UnknownObj)

    Scope (\_PR.CPU0)
    {
        Method (_CST, 0, NotSerialized)
        {
            If (_OSI ("Darwin"))
            {
                If ((CFGD & 0x80))
                {
                    Return (Package (0x04)
                    {
                        0x03,
                        Package (0x04)
                        {
                            ResourceTemplate () { Register (FFixedHW, 0x01, 0x02, 0x0000000000000000, 0x01, ) },
                            0x01, 0x01, 0x3E8
                        },
                        Package (0x04)
                        {
                            ResourceTemplate () { Register (FFixedHW, 0x01, 0x02, 0x0000000000000010, 0x01, ) },
                            0x02, 0x01, 0x1F4
                        },
                        Package (0x04)
                        {
                            ResourceTemplate () { Register (FFixedHW, 0x01, 0x02, 0x0000000000000030, 0x03, ) },
                            0x04, 0x39, 0x64
                        }
                    })
                }

                If ((CFGD & 0x20))
                {
                    Return (Package (0x03)
                    {
                        0x02,
                        Package (0x04)
                        {
                            ResourceTemplate () { Register (FFixedHW, 0x01, 0x02, 0x0000000000000000, 0x01, ) },
                            0x01, 0x01, 0x3E8
                        },
                        Package (0x04)
                        {
                            ResourceTemplate () { Register (FFixedHW, 0x01, 0x02, 0x0000000000000010, 0x01, ) },
                            0x02, 0x01, 0x1F4
                        }
                    })
                }

                Return (Package (0x02)
                {
                    0x01,
                    Package (0x04)
                    {
                        ResourceTemplate () { Register (FFixedHW, 0x01, 0x02, 0x0000000000000000, 0x01, ) },
                        0x01, 0x01, 0x3E8
                    }
                })
            }

            Return (XCST ())
        }

        Method (XCST, 0, NotSerialized)
        {
            If (((CFGD & 0x01000000) && !(PDC0 & 0x10)))
            {
                Return (Package (0x02)
                {
                    One,
                    Package (0x04)
                    {
                        ResourceTemplate ()
                        {
                            Register (FFixedHW,
                                0x00,               // Bit Width
                                0x00,               // Bit Offset
                                0x0000000000000000, // Address
                                ,)
                        },

                        One,
                        0x9D,
                        0x03E8
                    }
                })
            }

            If (((CFGD & 0x00200000) && (PDC0 & 0x0200)))
            {
                If (((CFGD & 0x0200) && !PWRS))
                {
                    Return (Package (0x04)
                    {
                        0x03,
                        Package (0x04)
                        {
                            ResourceTemplate ()
                            {
                                Register (FFixedHW,
                                    0x01,               // Bit Width
                                    0x02,               // Bit Offset
                                    0x0000000000000000, // Address
                                    0x01,               // Access Size
                                    )
                            },

                            One,
                            One,
                            0x03E8
                        },

                        Package (0x04)
                        {
                            ResourceTemplate ()
                            {
                                Register (FFixedHW,
                                    0x01,               // Bit Width
                                    0x02,               // Bit Offset
                                    0x0000000000000010, // Address
                                    0x01,               // Access Size
                                    )
                            },

                            0x02,
                            One,
                            0x01F4
                        },

                        Package (0x04)
                        {
                            ResourceTemplate ()
                            {
                                Register (FFixedHW,
                                    0x01,               // Bit Width
                                    0x02,               // Bit Offset
                                    0x0000000000000050, // Address
                                    0x03,               // Access Size
                                    )
                            },

                            0x03,
                            0xA2,
                            0x64
                        }
                    })
                }

                If ((CFGD & 0x80))
                {
                    Return (Package (0x03)
                    {
                        0x02,
                        Package (0x04)
                        {
                            ResourceTemplate ()
                            {
                                Register (FFixedHW,
                                    0x01,               // Bit Width
                                    0x02,               // Bit Offset
                                    0x0000000000000000, // Address
                                    0x01,               // Access Size
                                    )
                            },

                            One,
                            One,
                            0x03E8
                        },

                        Package (0x04)
                        {
                            ResourceTemplate ()
                            {
                                Register (FFixedHW,
                                    0x01,               // Bit Width
                                    0x02,               // Bit Offset
                                    0x0000000000000030, // Address
                                    0x03,               // Access Size
                                    )
                            },

                            0x02,
                            0x39,
                            0x64
                        }
                    })
                }

                If ((CFGD & 0x40))
                {
                    Return (Package (0x03)
                    {
                        0x02,
                        Package (0x04)
                        {
                            ResourceTemplate ()
                            {
                                Register (FFixedHW,
                                    0x01,               // Bit Width
                                    0x02,               // Bit Offset
                                    0x0000000000000000, // Address
                                    0x01,               // Access Size
                                    )
                            },

                            One,
                            One,
                            0x03E8
                        },

                        Package (0x04)
                        {
                            ResourceTemplate ()
                            {
                                Register (FFixedHW,
                                    0x01,               // Bit Width
                                    0x02,               // Bit Offset
                                    0x0000000000000020, // Address
                                    0x03,               // Access Size
                                    )
                            },

                            0x02,
                            0x11,
                            0xFA
                        }
                    })
                }

                If ((CFGD & 0x20))
                {
                    Return (Package (0x03)
                    {
                        0x02,
                        Package (0x04)
                        {
                            ResourceTemplate ()
                            {
                                Register (FFixedHW,
                                    0x01,               // Bit Width
                                    0x02,               // Bit Offset
                                    0x0000000000000000, // Address
                                    0x01,               // Access Size
                                    )
                            },

                            One,
                            One,
                            0x03E8
                        },

                        Package (0x04)
                        {
                            ResourceTemplate ()
                            {
                                Register (FFixedHW,
                                    0x01,               // Bit Width
                                    0x02,               // Bit Offset
                                    0x0000000000000010, // Address
                                    0x01,               // Access Size
                                    )
                            },

                            0x02,
                            One,
                            0x01F4
                        }
                    })
                }

                Return (Package (0x02)
                {
                    One,
                    Package (0x04)
                    {
                        ResourceTemplate ()
                        {
                            Register (FFixedHW,
                                0x01,               // Bit Width
                                0x02,               // Bit Offset
                                0x0000000000000000, // Address
                                0x01,               // Access Size
                                )
                        },

                        One,
                        One,
                        0x03E8
                    }
                })
            }

            If (((CFGD & 0x00200000) && (PDC0 & 0x0100)))
            {
                If (((CFGD & 0x0200) && !PWRS))
                {
                    Return (Package (0x04)
                    {
                        0x03,
                        Package (0x04)
                        {
                            ResourceTemplate ()
                            {
                                Register (FFixedHW,
                                    0x01,               // Bit Width
                                    0x02,               // Bit Offset
                                    0x0000000000000000, // Address
                                    0x01,               // Access Size
                                    )
                            },

                            One,
                            One,
                            0x03E8
                        },

                        Package (0x04)
                        {
                            ResourceTemplate ()
                            {
                                Register (SystemIO,
                                    0x08,               // Bit Width
                                    0x00,               // Bit Offset
                                    0x0000000000000414, // Address
                                    ,)
                            },

                            0x02,
                            One,
                            0x01F4
                        },

                        Package (0x04)
                        {
                            ResourceTemplate ()
                            {
                                Register (SystemIO,
                                    0x08,               // Bit Width
                                    0x00,               // Bit Offset
                                    0x0000000000000418, // Address
                                    ,)
                            },

                            0x03,
                            0xA2,
                            0x64
                        }
                    })
                }

                If ((CFGD & 0x80))
                {
                    Return (Package (0x03)
                    {
                        0x02,
                        Package (0x04)
                        {
                            ResourceTemplate ()
                            {
                                Register (FFixedHW,
                                    0x01,               // Bit Width
                                    0x02,               // Bit Offset
                                    0x0000000000000000, // Address
                                    0x01,               // Access Size
                                    )
                            },

                            One,
                            One,
                            0x03E8
                        },

                        Package (0x04)
                        {
                            ResourceTemplate ()
                            {
                                Register (SystemIO,
                                    0x08,               // Bit Width
                                    0x00,               // Bit Offset
                                    0x0000000000000416, // Address
                                    ,)
                            },

                            0x02,
                            0x39,
                            0x64
                        }
                    })
                }

                If ((CFGD & 0x40))
                {
                    Return (Package (0x04)
                    {
                        0x03,
                        Package (0x04)
                        {
                            ResourceTemplate ()
                            {
                                Register (FFixedHW,
                                    0x01,               // Bit Width
                                    0x02,               // Bit Offset
                                    0x0000000000000000, // Address
                                    0x01,               // Access Size
                                    )
                            },

                            One,
                            One,
                            0x03E8
                        },

                        Package (0x04)
                        {
                            ResourceTemplate ()
                            {
                                Register (SystemIO,
                                    0x08,               // Bit Width
                                    0x00,               // Bit Offset
                                    0x0000000000000414, // Address
                                    ,)
                            },

                            0x02,
                            One,
                            0x01F4
                        },

                        Package (0x04)
                        {
                            ResourceTemplate ()
                            {
                                Register (SystemIO,
                                    0x08,               // Bit Width
                                    0x00,               // Bit Offset
                                    0x0000000000000415, // Address
                                    ,)
                            },

                            0x03,
                            0x11,
                            0xFA
                        }
                    })
                }

                If ((CFGD & 0x20))
                {
                    Return (Package (0x03)
                    {
                        0x02,
                        Package (0x04)
                        {
                            ResourceTemplate ()
                            {
                                Register (FFixedHW,
                                    0x01,               // Bit Width
                                    0x02,               // Bit Offset
                                    0x0000000000000000, // Address
                                    0x01,               // Access Size
                                    )
                            },

                            One,
                            One,
                            0x03E8
                        },

                        Package (0x04)
                        {
                            ResourceTemplate ()
                            {
                                Register (SystemIO,
                                    0x08,               // Bit Width
                                    0x00,               // Bit Offset
                                    0x0000000000000414, // Address
                                    ,)
                            },

                            0x02,
                            One,
                            0x01F4
                        }
                    })
                }

                Return (Package (0x02)
                {
                    One,
                    Package (0x04)
                    {
                        ResourceTemplate ()
                        {
                            Register (FFixedHW,
                                0x01,               // Bit Width
                                0x02,               // Bit Offset
                                0x0000000000000000, // Address
                                0x01,               // Access Size
                                )
                        },

                        One,
                        One,
                        0x03E8
                    }
                })
            }

            If (((CFGD & 0x0200) && !PWRS))
            {
                Return (Package (0x04)
                {
                    0x03,
                    Package (0x04)
                    {
                        ResourceTemplate ()
                        {
                            Register (FFixedHW,
                                0x00,               // Bit Width
                                0x00,               // Bit Offset
                                0x0000000000000000, // Address
                                ,)
                        },

                        One,
                        One,
                        0x03E8
                    },

                    Package (0x04)
                    {
                        ResourceTemplate ()
                        {
                            Register (SystemIO,
                                0x08,               // Bit Width
                                0x00,               // Bit Offset
                                0x0000000000000414, // Address
                                ,)
                        },

                        0x02,
                        One,
                        0x01F4
                    },

                    Package (0x04)
                    {
                        ResourceTemplate ()
                        {
                            Register (SystemIO,
                                0x08,               // Bit Width
                                0x00,               // Bit Offset
                                0x0000000000000418, // Address
                                ,)
                        },

                        0x03,
                        0xA2,
                        0x64
                    }
                })
            }

            If ((CFGD & 0x80))
            {
                Return (Package (0x03)
                {
                    0x02,
                    Package (0x04)
                    {
                        ResourceTemplate ()
                        {
                            Register (FFixedHW,
                                0x00,               // Bit Width
                                0x00,               // Bit Offset
                                0x0000000000000000, // Address
                                ,)
                        },

                        One,
                        One,
                        0x03E8
                    },

                    Package (0x04)
                    {
                        ResourceTemplate ()
                        {
                            Register (SystemIO,
                                0x08,               // Bit Width
                                0x00,               // Bit Offset
                                0x0000000000000416, // Address
                                ,)
                        },

                        0x02,
                        0x39,
                        0x64
                    }
                })
            }

            If ((CFGD & 0x40))
            {
                Return (Package (0x04)
                {
                    0x03,
                    Package (0x04)
                    {
                        ResourceTemplate ()
                        {
                            Register (FFixedHW,
                                0x00,               // Bit Width
                                0x00,               // Bit Offset
                                0x0000000000000000, // Address
                                ,)
                        },

                        One,
                        One,
                        0x03E8
                    },

                    Package (0x04)
                    {
                        ResourceTemplate ()
                        {
                            Register (SystemIO,
                                0x08,               // Bit Width
                                0x00,               // Bit Offset
                                0x0000000000000414, // Address
                                ,)
                        },

                        0x02,
                        One,
                        0x01F4
                    },

                    Package (0x04)
                    {
                        ResourceTemplate ()
                        {
                            Register (SystemIO,
                                0x08,               // Bit Width
                                0x00,               // Bit Offset
                                0x0000000000000415, // Address
                                ,)
                        },

                        0x03,
                        0x11,
                        0xFA
                    }
                })
            }

            If ((CFGD & 0x20))
            {
                Return (Package (0x03)
                {
                    0x02,
                    Package (0x04)
                    {
                        ResourceTemplate ()
                        {
                            Register (FFixedHW,
                                0x00,               // Bit Width
                                0x00,               // Bit Offset
                                0x0000000000000000, // Address
                                ,)
                        },

                        One,
                        One,
                        0x03E8
                    },

                    Package (0x04)
                    {
                        ResourceTemplate ()
                        {
                            Register (SystemIO,
                                0x08,               // Bit Width
                                0x00,               // Bit Offset
                                0x0000000000000414, // Address
                                ,)
                        },

                        0x02,
                        One,
                        0x01F4
                    }
                })
            }

            Return (Package (0x02)
            {
                One,
                Package (0x04)
                {
                    ResourceTemplate ()
                    {
                        Register (FFixedHW,
                            0x00,               // Bit Width
                            0x00,               // Bit Offset
                            0x0000000000000000, // Address
                            ,)
                    },

                    One,
                    One,
                    0x03E8
                }
            })
        }
    }

    Scope (\_PR.CPU1) { Method (_CST, 0, NotSerialized) { Return (\_PR.CPU0._CST ()) } }
    Scope (\_PR.CPU2) { Method (_CST, 0, NotSerialized) { Return (\_PR.CPU0._CST ()) } }
    Scope (\_PR.CPU3) { Method (_CST, 0, NotSerialized) { Return (\_PR.CPU0._CST ()) } }
}
