//
//  SMC5920G.cpp
//  VirtualSMC plugin for the Acer Aspire 5920G (Core 2 Duo T9300, GeForce 8600M GS, ICH8M, ENE EC),
//  Mac OS X 10.6 - 10.7, x86_64.
//
//  Sensors published as SMC keys (sp78, degrees C):
//    TC0C TC1C          CPU core 0 / core 1 die     IA32_THERM_STATUS (MSR 0x19C) on each core, Tj max 105 C (T9300)
//    TC0D TC0E TC0F TC0H CPU die (hottest core)
//    TC0P               CPU proximity                EC register CTMP (EC 0x58) through ACPI ACSM.TCPU
//    TG0D TG0H          GPU die                      G86 on-die sensor, BAR0 + 0x20400 (nv84+ register, as nouveau)
//    TG0P               GPU proximity                EC RAM 0x59, the EC's own GPU reading (tracks the die value; 1.3.1)
//                       TG0D/TG0H fall back to it while the BAR0 sensor is not mapped
//  Fan (1.2.0), configured from the personality in Info.plist, off while FanReg is 0xFF:
//    FanReg / FanRegHi  EC RAM offset of the fan value (low byte) / high byte (0xFF = none), read with ACSM.ECRB
//    FanFormat          0: RPM = raw * FanScale     1: RPM = 16-bit raw (Hi<<8|Lo)     2: RPM = FanScale / raw (tach period)
//                       3 (1.4.0, this machine): the EC's own tach + RPM regulator through ACSM.FANS / FANL / FANA, below
//    FanMin / FanMax    RPM published as F0Mn / F0Mx      FanPollSec  read interval (default 2)
//    Keys: FNum (ui8 = 1), F0Ac (fpe2, actual RPM), F0Mn, F0Mx (fpe2). "fan-raw" / "fan-rpm" on the node.
//  Fan, FanFormat 3 (1.4.0). Read from the EC firmware (WPC8769L, CR16C code in the BIOS image, disassembled):
//    EC 0x5C/0x5D  tach period: 32.768 kHz ticks between two tach pulses (MFT16 capture TCRB, inverted), 0 = no pulse
//                  since the last read. 2 pulses per turn: RPM = 60 * 32768 / 2 / period = 983040 / period (FanScale).
//    EC 0x55       level 0-4 the firmware's thermal table wants (CPU EC 0x58 / GPU EC 0x59 with hysteresis)
//    EC 0x5E       level the firmware's RPM regulator holds: it steps the PWM duty by 1 until the period is inside
//                  that level's window (table A, or table B when EC 0x63 bit 1 is set). Level 0 = fan stopped.
//                  Windows in RPM (A / B): L1 2701-2900 / 2801-2997, L2 3299-3498 / 3355-3549, L3 3696-3901 / 3901-4096,
//                  L4 4096-4293 / 4045-4408.
//    Control, the way a real SMC's minimum speed works (iStat Menus, smcFanControl): writing F0Mn (or F0Tg with FS! bit 0)
//    sets a floor; the fan level becomes max(firmware level, lowest level whose window reaches the floor). Only ever
//    raised above the firmware's choice, never lowered; the firmware's thermal table keeps running and can always go
//    higher. ACSM.FANL(l) sets EC 0x5E = l (1-4 only). Releasing the floor hands the fan back: EC 0x5E = firmware
//    level, or, when the firmware wants the fan off, EC 0x55 = 1 so the firmware's own step-down switches it off
//    (ACSM.FANA). Floors below FanFloorMin (1000 RPM) mean "no floor". Off with FanControl = 0 or -smc5920g-nofanctl.
//    Keys: FNum, F0ID ("Exhaust"), F0Ac, F0Mn (rw), F0Mx, F0Tg (rw), FS! (rw). Node: fan-period, fan-rpm,
//    fan-level-auto, fan-level-held, fan-floor-rpm, fan-floor-level, fan-forced, fan-writes.
//  CPU core voltage (1.3.0): VC0C (fp2e) = 0.7125 V + 12.5 mV x VID (IA32_PERF_STATUS[6:0], Penryn mobile),
//    the same ladder as SSDT-CpuPm (5g: VID 0x22 = 1.1375 V at 12.5x, 0x29 = 1.225 V at the 13.5x IDA point,
//    0x17 = 1.000 V at 6x).
//  MCH (PM965) thermal sensor (1.3.0): ACSM.MCHT raw block published as "mch-therm" {TSC1, TSS1, TR1, RTR1, TSTTP1}.
//    TN0D / TN0P only when the personality has MchCalMul != 0:  T(C) = (MchCalAdd + MchCalMul * TR1) / 100.
//  Diagnostics on the ACSM IORegistry node:
//    "ec-ram"           EC RAM snapshot (1.5.41: ECRB sweep, 16 bytes a tick; ACSM.ECDM no longer used), to map the fan registers
//    "cpu-temps", "gpu-temp", "ec-cpu-temp", "tjmax", "gpu-bar0"
//
//  Radio control (Acer 5920G preference pane / acer-wifi-sync daemon):
//    "wlan-radio", "bt-radio"   OSBoolean, real radio state from EC RAM 0x60 (WLST/BLTS) via ACSM.RFEC, every 2 s
//    setProperties({"wlan-radio": bool} / {"bt-radio": bool}) switches the radio exactly like the hardware
//    button: ACSM.RFST -> EC0.RFSW -> SMI 0x91 (Launch Manager path) -> EC private command 0x23-0x26
//  CPU: "cpu-perf-status" (MSR 0x198 per core), "cpu-ratio-x10" (12.5x = 125), "cpu-vid"
//  Performance telemetry (1.3.2), refreshed every second (the EC RAM dump stays at EcDumpSec):
//    "cpuN-ratio-x10"     current bus ratio of core N (IA32_PERF_STATUS[12:8] + N/2 bit 14)
//    "cpuN-busy"          C0 residency of core N over the last second, per mille (MPERF vs wall time)
//    "cpuN-mhz"           average clock of core N while it ran (nominal x APERF / MPERF); 0 = idle all second
//    "cpu-tsc-khz"        TSC ticks per wall-clock ms on core 0 (2500000 when the TSC never stops)
//    "cpu-tcc-sec"        seconds since boot with the thermal control circuit active (THERM_STATUS bit 0)
//    "cpu-prochot-sec"    seconds since boot with PROCHOT#/FORCEPR# asserted by the platform (bit 2)
//    "gpu-core-mhz", "gpu-shader-mhz", "gpu-mem-mhz"   G86 clocks from the PLL registers (nouveau nv50_clk_read,
//                         chipset 0x84/0x86 paths), "gpu-clk-regs" raw: 101000 c040 e81c 4008 400c 4020 4024 4028 402c 4030 4034 4700
//
//  CPU P-state limit (1.3.3): Apple's MacBookPro4,1 thermal profile (ACPI_SMC_PlatformPlugin, every release 10.5 - 10.11)
//    has no "PLimitDict" for its CPU control loop, so the loop starts at PLimit = last P-state (1200 MHz here) and waits
//    for the SMC to send the real limit (AppleSMC smcIH -> callPlatformFunction("SMC_PLimit_Notification")). VirtualSMC
//    never raises that event, so the CPU stayed at 6x on every MacBookPro4,1 boot (collect-perf 14 Nov: 1200 MHz at
//    95 % load; ioreg CPUPLimit = 8; MacBookPro5,1, whose profile has PLimitDict 0, showed CPUPLimit 0). We send that
//    notification the way AppleSMC does (interface version 1: {u16 1, u16 16, u32 cpu, u32 gpu, u32 mem}) whenever the
//    plugin's "CPUPLimit" differs from what we want: 0 normally, "PLimitHot" (4 = 2.0 GHz) while the hottest core is at
//    or above "PLimitHotC" (100 C) until it is back at "PLimitCoolC" (90 C), as the real SMC would. Off with boot-arg
//    -smc5920g-noplimit or personality key PLimitSync = 0. Properties: plimit-*.
//
//  CPU MSRs (1.4.0), read with rdmsr_carefully at start on each core: "msr-boot" = 2 x 10 u64 (core 0, core 1) in the
//    order 0x17 0xCD 0xCE 0x198 0x199 0x19D 0x1A0 0xE2 0xEE 0xE7 (0 when the MSR faults), core 0 values also as
//    "msr-XXX" numbers. IA32_PERF_CTL bit 32 (IDA disengage, per core) is cleared at start if set (IdaEngage = 1).
//    Every second: "cpuN-perf-ctl" (IA32_PERF_CTL), "cpuN-ida-sec" (seconds in which APERF ran faster than MPERF, i.e.
//    the core spent time in Intel Dynamic Acceleration), "cpuN-mhz-max" (highest APERF/MPERF clock seen).
//
//  Sleep / wake (1.5.0). Until 1.4.0 the 1 s timer kept running ACPI EC methods (TCPU, RFEC, FANS, ECDM ...) and an
//    all-CPU rendezvous straight through the sleep transition and fired again the moment the CPUs came back, before
//    AppleACPIPlatform had run _WAK and before the EC driver was powered on again. Now:
//    - priority sleep/wake interest: kIOMessageSystemWillSleep stops the timer inside the work-loop gate (so no tick is
//      half way through an ACPI call), hands a forced fan back to the EC firmware, refuses radio switching;
//      kIOMessageSystemHasPoweredOn (all drivers awake) restarts the timer 3 s later.
//    - sleep / wake trace that survives a forced power-off: EC RAM 0xF0-0xFE (unused by the EC firmware and the
//      DSDT; the EC stays powered) written through the EC's second host port 0x68/0x6C (1.5.2: command 0x08 + data
//      byte = address, command 0x06 + data byte = value; AppleACPIEC never uses that port, so no ACPI and no locks):
//        F0 magic A5   F1 sleeps   F2 stage   F3 PM trace phase   F4 loginwindow phase   F5-F8 PCI busy mask
//        F9 TSC skew class   FA wakes   (1.5.2:) FB SATA port 0 state   FC longest SATA stall (s)
//        FD seconds the kernel kept running after the wake started   FE GPU state
//      stage: 00 booted, 01 WillSleep (polling stopped), 02 IOPlatformSleepAction (last code before S3),
//        03 IOPlatformWakeAction (first code on the boot CPU after S3), 04 WillPowerOn (wake started),
//        05 HasPoweredOn (every driver awake), 06 wake + 5 s (timer and ACPI work again), 07 wake + 60 s.
//      The PM trace phase and PCI busy mask come from IOPMrootDomain's trace point handler
//      ("IOPMRegisterNVRAMTracePointHandler", the hook a real Mac's RTC uses): phase 0x13 = drivers going to sleep,
//      0x14 platform sleep, 0x21 drivers waking, 0x22 apps waking, 0x00 up; busy bit n = n-th entry of
//      IOPMrootDomain "PCITopLevel" still changing power. The previous boot's record is read at start and published
//      as "last-sleep" (+ IOLog), and handed to the root domain, which logs "Sleep failure code" and sets
//      SleepWakeFailureCode when the last wake did not finish. Off with SleepTrace = 0 or -smc5920g-notrace.
//    - IOPlatformSleepAction / IOPlatformWakeAction (priority 0x10000): stage 02 / 03 + wake counter.
//    - TSC: cores compared after every wake (+5 s) and at start: "tsc-skew-boot" / "tsc-skew-wake" (cycles,
//      core 1 - core 0) and the class in EC F9 (1 < 1 us, 2 < 1 ms, 3 larger). "tsc-hpet-khz" = TSC rate measured
//      against the HPET main counter (independent 14.318 MHz clock) every second: 2500000 only when the core never
//      entered C3 / C4 (the Penryn TSC stops there, see 1.5.18 and "tsc-running-pct"); not a clock fault when lower.
//    - IA32_PERF_CTL IDA-disengage bit re-cleared after wake (the BIOS resume path may set it again).
//    - optional wake watchdog (boot-arg smc5920g-wakewd=<seconds>, alt-configs/config-wake-debug.plist): if
//      kIOMessageSystemHasPoweredOn has not arrived that long after the wake started, panic with the PM trace phase
//      and the PCI devices that never finished waking (debug=0x100 keeps the text on screen).
//  1.5.1: none of the above runs while the system boots: the previous record is read, the trace port armed, the PM
//    trace handler registered, the HPET mapped and the TSC compared 20 s after the kext starts (lateInit, from the
//    timer). 1.5.0 did it in start(), which overlapped the 10.6 VoodooPS2 controller's init (owner: ApplePS2Controller
//    panic on 10.6.8, Lion fine). The priority sleep/wake handler also no longer writes through the argument of
//    halt/restart messages (a plain number there, not an IOPowerStateChangeNotification).
//  1.5.2: the 1.5.0 / 1.5.1 trace never worked. The EC firmware's port-2 dispatcher (0x9788 command, 0x9ABE data,
//    tables 0x2DA68 / 0x2DAC6, indexed by command >> 4) sends commands 0x04-0x0F to the RAM access routine 0x97F4
//    (0x08 / 0x04 = address -> EC 0x101CC, 0x06 = write EC 0x10300 + address, 0x05 = read). Command 0x98 belongs to
//    0x9A74 instead: EC RAM 0x63 bits 0-1 = data & 3 (TJ85 = CPU Tj 105 C thermal mode, RPM window table B), so the
//    1.5.1 boot-time write (address byte 0xF0) cleared both bits until the next boot; the BIOS sets 0x63 = 0x13 again
//    on every boot (ec-ram dumps 14 Nov). 0x08 / 0x06 now; nothing else on that port is ever sent.
//    Wake monitor: from kIOMessageSystemWillPowerOn, once a second on its own work loop for 300 s: FD = seconds since
//    the wake started, FB = SATA port 0 state (AHCI ABAR, read only): bit 0 PHY up (SSTS.DET 3), bits 1-2 link power
//    (1 active, 2 partial, 3 slumber), bit 3 TFD.BSY, bit 4 TFD.DRQ, bit 5 TFD.ERR, bit 6 commands outstanding
//    (PxCI | PxSACT), bit 7 PxCMD.ST + CR (port running), 0xFF = registers unreadable; FC = longest run of seconds
//    with the same commands outstanding; FE = GPU (from HasPoweredOn): 1 BAR0 reads all ones, 2 PMC_BOOT_0 as at
//    boot, 3 something else. With smc5920g-wakewd=<s> it also panics (text on screen with debug=0x100) when
//    HasPoweredOn has not come <s> seconds after the wake started, or when SATA has had the same commands
//    outstanding for 30 s. SATA registers: "sata-boot" / "sata-sleep" / "sata-wake" + IOLog.
//  1.5.3 (14 Nov 17:30): owner, 10.6.8 with 1.5.2 + ahcidisk=0x200: the machine wakes, but apps and menus no longer
//    open (the disk stopped answering). The EC trace held nothing at the next boot (Lion 17:18: "no record" - EC RAM
//    0xF0-0xFE did not survive the forced power-off), so the wake monitor now also publishes
//    "wake-monitor" (live, once a second, readable by anything still running: ioreg, the menu bar app) and checks:
//    - ICH8M SATA PCS (D31:F2 config 0x92, port enable bits 0-5): read at boot and at IOPlatformWakeAction through
//      PCI Express config space (MCFG 0xE0000000; checked vendor 8086 class 010601). If the BIOS resume path left a
//      port disabled that was enabled at boot, the bit is set again before AppleICH8AHCI wakes (what Linux's ahci
//      driver does after every reset: "If platform firmware failed to enable ports, try to enable them here").
//      "sata-pcs" = boot / wake values and how many times it was restored.
//    - stalls: same commands outstanding (PxCI | PxSACT), an interrupt status that nobody clears (PxIS != 0
//      unchanged), or the PHY down (SSTS.DET != 3); with smc5920g-wakewd any of them for 30 s panics with the
//      registers on screen.
//    Fan: setProperties "fan-menu-level" (0 = automatic, 1-4 = minimum EC level; the menu bar app) next to the SMC
//    F0Mn / F0Tg floor: the higher of the two wins. "fan-level-rpm" = 8 x u32 (level 1 low, high ... level 4) of the
//    window table in use. gpu-temp, ec-cpu-temp, ec-gpu-temp every 2 s (were every EcDumpSec).
//  1.5.4 (14 Nov 20:00): on request. The WLAN indicator is the card's
//    LED_WLAN# pin; Apple's Broadcom drivers have no LED code. SMC5920G drives the LED GPIO named in the card's SPROM
//    (BAR0 + 4 KB shadow) through the card's chipcommon (fixed at BAR0 + 12 KB on Broadcom PCIe, so the driver's BAR0
//    window is never moved): on while the WLAN radio (EC WLST) is on, every 2 s check, re-asserted every 10 s and
//    after wake; only while the card is in D0 with memory decode on and chipcommon reads chip 0x4311 / 0x4312.
//    ioreg: "wlan-led", "wlan-led-pin", "wlan-bar0". Off: personality key WlanLed = 0 or boot arg -smc5920g-noled.
//    setProperties "wlan-led-mode" (0 follows the radio, 1 always on, 2 always off; pane / menu bar app, which
//    re-apply the saved mode at login). "smc5920g-version" for the pane.
//  1.5.5 (14 Nov 21:00): on request (1.5.4). The light stayed dark and 1.5.4 said
//    nothing about why: "wlan-led" now always says what happens (card not found / not in D0 / chipcommon id / GPIO
//    driven, with the gpio control / out / enable registers before and after). An SPROM without LED bytes (0xFF) now
//    gets b43's defaults (GPIO 1 = radio, active high) instead of no light; rev 5 SPROMs read their LED bytes at 0x76.
//    setProperties "wlan-led-user" picks the GPIO by hand (0xFF auto, 0-3, | 0x80 active low; pane / menu bar), and a
//    pin given up is put back the way the card had it. "wlan-led-sprom" shows the SPROM bytes.
//  1.5.6 (14 Nov 22:30): on request - every option went to the WRONG
//    card. 1.5.4 / 1.5.5 took the first Broadcom card registered: the DW1395 (14e4:4315, RP02, BAR0 0xCFD00000)
//    registers ~1.7 s before the BCM4311 behind RP04 (0xCFE00000), so the LED GPIOs of the second socket were driven
//    (its chipcommon also reads chip 0x4312, so every check passed; its SPROM shadow read rev 0 / 0xFF). findWlan now
//    reads RP04's secondary bus straight from MCFG: if a Broadcom card sits there, only that card is used (waits for it
//    to register); another slot only when RP04 has none. "wlan-led-card" names the card and slot.
//    "wlan-hw-radio": the card's own view of W_DISABLE# (802.11 core 0x158 bit 16, b43 b43_is_hw_radio_enabled),
//    read only when the driver's BAR0 window (config 0x80) is on the 802.11 core (IDHIGH core 0x812) before and after.
//    Owner: "ability to turn wifi back on gone again" after a sleep with WiFi off. The EC's button routine (0x85F2 / BT
//    0x8654) ignores the button while EC 0x60 bit 0 / 1 is clear; _WAK copies \_SB.WLAN / BTEN (SMI1+0x110, which the
//    S3 resume SMI may rewrite) into those bits. Every radio poll now reads EC 0x60 (ECRB, no SMI) and, if a gate is
//    clear, calls EC0.RFAR (SSDT-RADIO v5: NVS + EC bits = 1, no SMI), at most every 10 s. "radio-gates" reports it.
//    "wlan-radio-cycles" / "bt-radio-cycles" exist from start (0): acer-wifi-sync missed the first cycle (None -> 1).
//    Owner 22:53, on the RP04 card: the light is GPIO 1, active low (confirmed), and the button works. Personality key
//    WlanLedPin (0x81 in our Info.plist) is now what "automatic" uses; 0xFF there = SPROM / b43 defaults as before.
//  1.5.7 (14 Nov 23:55): on request. The BT module (BCM2045 "Acer Module",
//    USB) loses power in S3 and has to re-enumerate on wake; once it did not (Lion, wake #2: no registerService).
//    Bluetooth wake watchdog: willSleep notes whether a Bluetooth HCI controller (IOBluetoothHCIController or a
//    subclass) is registered. 15 s after HasPoweredOn, if there was one, the EC says the BT radio is on (BLTS) and no
//    controller is back, the module is power-cycled once (ACPI RFCY 1: W_DISABLE# off 0.5 s, on); checked again 15 s
//    later, a second cycle if still missing. "bt-wake" reports what happened on the last wake (also logged).
//    Off: personality BtWakeFix = false or boot argument -smc5920g-nobtfix.
//  1.5.8 (19 Nov): on request; 1.5.7 logged nothing on
//    those wakes (10.6.8, 7 h and 1 h 44 sleeps: "Acer Module ... disconnected", SendHCIRequest e00002d6) - its
//    watchdog is silent when a controller object exists. Now: willSleep also notes the EC's BT radio bit; 8 s after
//    HasPoweredOn, if Bluetooth was on before the sleep, the module gets one long power-cycle (radio off 3 s, on:
//    a clean USB detach / attach once the system is up) - personality BtWakeCycle = 0 or -smc5920g-nobtcycle limits
//    that to "module / controller missing". Checked again at +22 / +38 / +54 s (EC radio off -> on; USB module or HCI
//    controller missing -> another cycle, 3 per wake). Outside the wake window: BT radio on, module seen since boot
//    and gone for 20 s -> cycle (2 per episode). Every step is logged with EC radio / gates / USB / HCI state and
//    kept in "bt-wake" / "bt-state".
//    WLAN: "wlan-hw-radio" logged every raw 0x158 change (hundreds of lines): now only on / off changes, 0xffffffff
//    reads (card not answering right after a wake) ignored, "off" needs two reads. EC says WLAN on but the card
//    still sees W_DISABLE# for 4 s -> the switch is applied again (RFST 0 1), at most every 30 s. Button gates are
//    read every tick (was every 2 s) and re-armed at most every 3 s (was 10 s), and right after a wake.
//  Radio (1.5.0): _Q90-_Q93 Notify ACSM -> state re-read on the next tick; setProperties "wlan-radio-cycle" /
//    "bt-radio-cycle" (true) power-cycle a radio through ACSM.RFCY (W_DISABLE# off 0.5 s, on); "wlan-radio-cycles" /
//    "bt-radio-cycles" count them (acer-wifi-sync 2.2 restarts the AirPort interface when the WLAN count changes).
//
//  No floating point, no Lilu runtime calls. Values are cached by a 1 s timer on our own work loop;
//  SMC reads only copy the cache.
//

#include <IOKit/IOService.h>
#include <IOKit/IOLib.h>
#include <IOKit/IOWorkLoop.h>
#include <IOKit/IOTimerEventSource.h>
#include <IOKit/IODeviceMemory.h>
#include <IOKit/IOMemoryDescriptor.h>
#include <libkern/OSByteOrder.h>
#include <IOKit/acpi/IOACPIPlatformDevice.h>
#include <libkern/c++/OSData.h>
#include <libkern/c++/OSNumber.h>
#include <libkern/c++/OSBoolean.h>
#include <IOKit/IOMessage.h>
#include <IOKit/pwr_mgt/RootDomain.h>
#include <IOKit/pwr_mgt/IOPM.h>
#include <libkern/c++/OSSerialize.h>
#include <VirtualSMCSDK/kern_vsmcapi.hpp>
#include <pexpert/pexpert.h>
#ifndef SMC5920G_LEO
#include <IOKit/IODeviceTreeSupport.h>              // 1.5.36: gIODTPlane (version_major comes with Lilu's kern_util.hpp)
#include <kern/thread_call.h>                         // 1.5.36: the framebuffer path runs off the workloop gate
#endif

//  1.5.10 (19 Nov 13:30): one version string. 1.5.9 still logged "started 1.5.8" and published smc5920g-version 1.5.8
//  (two literals were not bumped), so a 10.6.8 kernel.log could not tell the two builds apart. No functional change.
//  1.5.11 (19 Nov 14:30): on request. Every EcDumpSec (10) s the timer ran ACSM.ECDM,
//  a 255-byte EC RAM dump = 255 embedded-controller transactions inside one ACPI method, while the Fn-key events (_Qxx),
//  _BCM and the radio methods wait for the same EC. Nothing reads "ec-ram" any more (it was there to map the fan
//  registers). Now: one dump at start, then only if EcDumpSec is set in Info.plist (0 = off, the default).
//  ACPI notifications (radio keys) restart the timer at once instead of waiting for the next 1 s tick.
//  1.5.12 (19 Nov, on request; "add lid support, sleep and wake, perfect every time"):
//    - Logs of 18:23: after an idle sleep the EC reported AC present + battery full (EC RAM 0x40 bit 0, 0x71 bit 1)
//      while 2.4 A flowed at 12.2 V (17:31: 12.5 V, 0 A): the EC's own state, which also drives the charge light.
//      Nothing in the firmware's _PTS writes the EC for S3. The only raw EC traffic around a sleep is this kext's
//      trace (port 0x68/0x6C writes to EC RAM 0xF0-0xFE), a diagnostic whose job ended on 14 Nov (wake fixed).
//      SleepTrace now defaults to 0 (Info.plist SleepTrace = 1 turns it back on). UNPROVEN as the cause: the kext
//      now logs the EC power bytes (0x40, 0x71, 0x72, current, remaining) before each sleep, 3 s after each wake and at
//      start, so the next log shows whether the EC flags still change across a sleep.
//    - Lid: the firmware's \_SB.LID._LID returns the level of ICH8M GPIO 6 (GPIOBASE 0x1180 + 0x0C bit 6, high = open)
//      and GPE 0x16 notifies. 16 sleeps in the logs, none with cause 1 (clamshell): no evidence the GPE path ever
//      told OS X. The timer now reads the same pin every second; when it has been stable for 2 s and differs from
//      IOPMrootDomain's AppleClamshellState, the kext sends kIOPMClamshellClosed / kIOPMClamshellOpened itself (what
//      AppleACPILid does), once per change, and logs which path told the system. "lid-open" / "lid-source" in ioreg.
//      LidControl = 0 or -smc5920g-nolid turns it off. Lid-open WAKE is hardware: GPIO 6 is in the core well (off in
//      S3) and LID has no _PRW; this kext cannot add it.
//  1.5.13 (19 Nov): brightness stalls (owner: every brightness step freezes things for a moment; the menu bar app
//    measured IODisplaySetFloatParameter at 1005 or 2007 ms). The firmware path is _BCM = one EC write (BLVL) under
//    MUT1, no SMI. One-time measurement 20 s after start: \_SB.PCI0.PEGP.VGA.LCD._BQC, then _BCM with that same level
//    three times (nothing changes on screen), each timed -> IOLog + ioreg "bcm-test". ~1000 ms here = the EC / ACPI EC
//    transaction itself is slow for this register, whatever the display stack does; a few ms = the delay is above
//    ACPI (ACPIBacklight / IODisplay). BcmTest = 0 turns it off.
//  1.5.14 (19 Nov): the 1.5.13 test answered it: firmware _BCM with an unchanged level = 1001 / 2002 ms (two boots,
//    six calls). The method is one EC field write, so EC writes through the ACPI EC driver cost a 1 s time-out per
//    phase here. SSDT-BKLT v7 writes BLVL with the EC's port protocol instead (PNLF.ECWR). The test now times that
//    path (PNLF.TBCM, same level, three times) and reports how long the EC kept its input buffer full afterwards.
//    Logs of 19:40 also showed: lid close is reported by the firmware path (AppleACPILid) and the EC power flags are
//    consistent across sleeps with the trace off (AC 0, full 0 before and after) - the 1.5.12 change holds so far.
//  1.5.15 (19 Nov): "ec-backlight" = the EC's backlight level (0 - 9, EC RAM 0x51), read every second and published
//    when it changes: the menu bar app shows its brightness display only for Fn + arrows (the EC changes the level
//    itself there and OS X shows nothing), and needs the level the EC is at.
//  1.5.16 (19 Nov, on request):
//    lid-open wake TEST, only with boot-arg -smc5920g-lidwake (alt config config-lid-wake-test, which also loads
//    SSDT-LIDW: LID._PRW {0x18, 3} = the EC's SCI GPE as a wake event). The first try (SSDT-LIDW alone) woke in the
//    same second as every sleep: the EC's SCI was already asserted when the wake GPEs were armed (queries nobody
//    served after the ACPI EC driver powered down). Now IOPlatformSleepAction - the last code before S3, after the EC
//    driver is down, before ACPICA clears the GPE status and arms the wake GPEs - empties the EC's query queue over
//    ports 0x62 / 0x66 (QR_EC 0x84 while SCI_EVT), so the SCI line is released. Logged after the wake: the query
//    codes thrown away, GPE0_STS before / after the drain and at the wake, PM1_STS and the EC status at the wake.
//    Unknown: whether this EC raises an SCI for the lid while in S3 at all.
//  1.5.18 (25 Nov 2026, owner: instant power-off 7 - 8 minutes before the end of 10.8 / 10.10 USB installs; "improve
//    thermal performance"): THERMAL GUARD. Evidence (collect-perf 23 Nov, 10.9.5): cores 90 C after 30 s on two cores,
//    93 C after 20 s on one (IDA), fan already ~4500 RPM; "ec-cpu-temp" (EC CTMP 0x58, what the EC's own cut-off
//    looks at) 97 C while only collecting logs. The DSDT's _CRT is 105 C (EC TJ85 = 1) or 90 C (TJ85 = 0); OS X has no
//    ACPI thermal zone driver, so the first thing that reacts is the EC, by cutting the power. The P-state limit of
//    1.3.3 needs ACPI_SMC_PlatformPlugin and looked at the core sensors only.
//    Now, every second, guard temperature = the hotter of the hottest core (MSR 0x19C) and EC CTMP (30 - 125 C):
//      - fan: EC level 4 as the floor from "GuardFanC" (92) until 8 C below it (same FANL path as the menu bar app);
//      - on-demand clock modulation (IA32_CLOCK_MODULATION 0x19A, both cores, written in the per-core rendezvous):
//        50 % duty from "GuardC" (102), 25 % from GuardC + 2, off again at GuardC - 6. Independent of AppleIntelCPU-
//        PowerManagement and of the platform plugin, so it also works in installers. When the plugin is missing the
//        modulation starts at PLimitHotC + 2 instead (it stands in for the P-state limit). Only bits 4:1 are
//        written, only on CPUs with CPUID.1:EDX[22], and the MSR is cleared only where this kext set it.
//      - boot-arg smc5920g-cool=N (70 - 100; the installer configs use 88): P-state limit from N (back at N - 8),
//        fan floor from N - 8, modulation from N + 8. Slower while hot, but the install finishes.
//    Off: personality key ThermalGuard = 0 or boot-arg -smc5920g-noguard. Properties: thermal-guard (text),
//    guard-temp, guard-peak, guard-events, guard-seconds, guard-odcm (MSR 0x19A as read on each core), ec-tj85.
//    "tsc-hpet-khz" below the nominal rate is not a fault: the Penryn TSC stops in C3 / C4 and AppleIntelCPUPower-
//    Management rebases the kernel clock from the HPET (ntpd offsets of a few ms on 23 Nov); the ratio is the share
//    of the second the core was NOT in C3 / C4. New "tsc-running-pct" says so directly.
// 1.5.22 (26 Nov, owner's screenshots: the pane said "Failed (0xe00002c7)" for cool mode and it was off after a restart):
//    setProperties answered kIOReturnUnsupported when the call held only "cool-mode" (the early return listed the fan,
//    LED and GPIO keys but not cm), although the mode had been applied. The pane took that as a failure and never saved
//    CoolModeC, so the menu bar app had nothing to re-apply at the next start.
// 1.5.23 (26 Nov, on request). collect-perf 26 Nov 00:53 - 08:13 (10.9.5, cool mode 75): no core went above 2.0 GHz again,
//    idle included. The limit went on at 75 C of the guard temperature (the hotter of the cores and EC CTMP) and only came
//    off at 67 C, but EC CTMP sits at 69 - 73 C at idle, so it never came off. On 10.9.5 the plugin has no "CPUPLimit"
//    (its limit is IOPPFDiagDict.CPUPLimitDict.currentLimit), so "plimit-plugin-was" was always 255 and the notification
//    went out every 2 s. Without cool mode the limit started at 100 C only: 95 C cores at 2.5 GHz on 10.6.8 (23 Nov).
//    Now the P-state limit is a stepping controller on the hottest core, the way a real SMC holds a temperature: at or
//    above the target ("PLimitHotC", now 92 C; cool mode N: N) one P-state slower every 2 s (two from target + 5), at
//    most to "PLimitHot" (now 6 = 1.6 GHz; the clock modulation of the thermal guard is still the last resort), and at
//    or below the target - 6 one P-state faster every 4 s, back to 0 (full speed with IDA). The plugin's own value is
//    read back (CPUPLimit, else IOPPFDiagDict) and the notification goes out when it differs, or every 30 s when it
//    cannot be read. New properties: "plimit-now" (the plugin's limit, 255 = unknown), "plimit-mhz" (the fastest clock
//    it allows, from the plugin's PerformanceStateArray), "plimit-target" (C), "throttle" (one line for the pane and the
//    menu bar app), "throttle-sec" (seconds below full speed since boot), "throttle-events".
// 1.5.24 (26 Nov, on request). From the 25 Nov LaptopDumps (EC 0x60 = C0 at the picker
//    in all nine: radios on, button gates closed) and the firmware's own WMI radio path (WMID Z003 / Z004):
//    - The 1.5.8 WLAN re-apply ("EC radio on but the card still sees W_DISABLE#") never did anything: it called RFST,
//      and EC0.RFSW sends no SMI when the EC already reports the state asked for - which is exactly that case. Now the
//      first re-apply is a forced switch (EC0.RFSW f = 1: the SMI goes out although WLST says on), the next ones a
//      W_DISABLE# pulse (RFCY 0, which acer-wifi-sync answers with an AirPort restart). Still 30 s apart, 5 per boot.
//    - Every switch is checked: RFST's answer (SSDT-RADIO v6 waits up to 0.5 s for the EC) must be the state asked for;
//      if not, 0.3 s later the EC is read again, then one forced SMI, then a final read. A switch the EC never follows
//      is logged with the firmware's own answer (ACSM.RFGT: WMID PHSR 1, the getter Windows' Launch Manager uses) and
//      counted. "radio-last-switch" (one line), "radio-switch-fails". setProperties returns an error for it.
//    - SSDT-WAK v1007 + SSDT-RADIO v6 RFPW open the button gates in the firmware _WAK itself; the re-arm here stays as
//      the fallback (and for an EFI without the new tables).
//    Also (owner, same day: the pointer "feels slow and stuttery a little bit"): the full EC RAM snapshot (ECDM, 255 EC
//    transactions in one ACPI method under EC0.MUT1) ran every 60 s (Info.plist EcDumpSec 60) - the same EC also runs
//    the keyboard and the touchpad (PS/2), and 1.5.11 already traced key delays to this dump. Now one full snapshot at
//    start (tick 10) and, every 10 s, only the nine bytes the menu bar app and the pane show (0x40 0x43 0x4C 0x51 0x54
//    0x58 0x59 0x60 0x77) are read again: 9 transactions per 10 s instead of 255 per minute. EcDumpSec still adds full
//    snapshots when set (Info.plist: 0). "ec-ram" is always 256 bytes now: ECDM's 255-byte buffer was published as is,
//    and the app only takes 256 (so the pane's EC rows stayed empty whenever ECDM worked).
// 1.5.26 (26 Nov, on request; collect-perf 16:57 and Collect Logs 17:23, 10.9.5, cool mode 75, Sims
//    games): busy 99 %, multiplier 12.5, but 918 MHz really run. The P-state limit looked at the cores only (68 - 81 C,
//    so it went to 1 - 2 steps and stopped), while the thermal guard looked at the hotter of the cores and EC CTMP,
//    which reads 8 - 12 C above the cores under load (82 - 90 C), and went straight to clock modulation (50 %, then
//    25 %). So the slow, inefficient brake did the work at full voltage, and the menu bar app's notice said "held at
//    2.5 GHz while it is at 68" during it. Now:
//    - the P-state limit also steps on the guard temperature: one step slower every 4 s from GuardC - 2 on the
//      guard sensor (two from GuardC), and faster again only when the cores are at or below PLimitCoolC AND the guard
//      sensor at or below GuardC - 6 (both of them cool);
//    - clock modulation is the last resort while the P-state limit works: only after 10 s at its slowest step with the
//      guard sensor still within 2 C of GuardC, or at the guard's own temperature without cool mode (102 C, 86 C when
//      the EC cuts at 90 C), or when there is no platform plugin (installers) or its calls fail;
//    - new properties for the app and the pane: "guard-stage" (0 off, 1 = 50 %, 2 = 25 %), "speed-cap-mhz" (the
//      fastest the processor may run now: P-state limit x modulation duty, 0 = no limit), "speed-full-mhz",
//      "speedup-core-c" / "speedup-sensor-c" (full speed again at or below both); "throttle" names the modulation and
//      both temperatures;
//    - the fan floor log lines ("floor ... set" / "back to the firmware", 74 + 73 today as the firmware moved between
//      levels 3 and 4) at most once per 2 minutes, with the number of quiet changes in between.
// 1.5.27 (27 Nov logs, El Capitan: no battery in the menu bar or Energy Saver; pmset -g ps "drawing from 'AC Power'"
//    with no battery while pmset -g rawbatt read it fine, and powerd's own log had "Using Batt(Charge: 0)" 27 s (and
//    95 s in the boot before) after it started): powerd adopts an internal battery only when one is there at its own
//    start (PowerManagement-572 _initializeBatteryCalculations; a later one is read but never published). Here
//    SMCBatteryManager tries to start once, waits 0.1 s for AppleSMC and gives up until the next start attempt, which on
//    10.11 came long after powerd. So from the first ticks: once AppleSMC is up and there is no AppleSmartBattery yet, a
//    resource is published (IOResources registers again: the IOResources drivers whose start failed are tried again),
//    at most 3 times 4 s apart, and the log says when the battery came ("battery: ... s after start").
// 1.5.28 (27 Nov 15:04 collect-perf on 10.11.6, cool mode 75: both cores 98 % busy at an average 1556 MHz, clock
//    modulation 50 % logged at "83 C (cores 68, EC 83)" and "83 C (cores 72, EC 83)"; on request): the guard
//    took the hotter of the cores and EC CTMP (EC RAM 0x58, the firmware's thermal-zone sensor) at face value, and
//    CTMP reads 11 - 15 C above the cores on this board (its own passive trip is 98 C). So cool mode halved the clock
//    with the cores near 70 C, and the fan floor (released 8 C under its start) never let go, because CTMP idles at
//    69 - 73 C. Now CTMP counts 10 C lower (EC_BIAS) for the speed and fan decisions, and at face value only from the
//    guard's own no-cool-mode temperature up (the firmware's power cut is close there). The fan floor releases 6 C
//    under its start. Every P-state limit change to or from "no limit" is logged, not only the first three sends.
//    kmod_info carried "1.5.7" since that version; it follows SMC5920G_VERSION now.
// 1.5.29 (27 Nov, on request the driver tidy-ups, "make sure you're not going to break or create hangs"):
//    - sleep: clock modulation this kext engaged is released before polling stops (one more per-core pass, the same
//      call every tick makes, inside the gate), so going to sleep and the first second after a wake run at full speed.
//      The guard engages it again on the first tick after the wake if it is still hot.
//    - start() no longer fails after the timer is armed and the service registered (it returned false when the
//      VirtualSMC notification could not be created, leaving a running timer on a driver IOKit then detaches): the fan,
//      radios, lid and guard work without the SMC keys, and the log line says "VirtualSMC notifier FAILED".
//    - setProperties "cool-mode" is applied on the work loop like the radio requests, so the guard never sees half of
//      a new set of temperatures.
// 1.5.30 (27 Nov evening logs, on request):
//    - 10.11 fresh install making the Sierra stick, no cool mode: "thermal guard: 102 C (cores 93, EC 102)" two seconds
//      after 92 C, against the EC's own cut at 105 C. Without cool mode the guard now starts at 98 C (GuardC, was 102)
//      and the fan floor at 88 C (GuardFanC, was 92), and the EC sensor counts at face value from 6 C under the guard
//      (the EC cut is near; below that it still counts 10 C lower, EC_BIAS).
//    - cool mode ran the processor at about 1.6 GHz at 70 - 76 C: full speed came back only 6 C under the target
//      (cores) and 6 C under the guard (sensor). Now 3 C and 4 C, so it holds the fastest step that keeps the target.
//    - fresh 10.10 / 10.11 installs: the battery driver came 70 s and over 90 s after start (DSMOS 48 s and 171 s). The
//      watch now lasts 4 minutes, and the SMCBatteryManager retries are spread over it (8, 16, 24, then every 40 s).
// 1.5.31 (28 Nov logs, El Capitan, no cool mode: the sensor beside the processor went 98 -> 101 -> 102 C with the guard
//    at 98, eleven guard events in 21 minutes, the fan already at its top level):
//    - the guard acts on where the sensor will be when the modulation lands (now + 2 x its rise per second) going up;
//      letting go still waits for the real temperature;
//    - the P-state limit steps at once when the sensor climbs 2 C/s or more within 4 C of the guard, and does not speed
//      up again for 10 s after a slow-down (it hunted between 9x and 12x);
//    - one "CPU speed limit" log line per change, at most every 30 s (always at its start and end).
//    The guard at 94 C on Yosemite 43 s after start was the stand-in for the P-state limit before the platform plugin
//    is there (cores' target + 2), as designed.
// 1.5.34 (3 Dec logs):
//    - BtWakeCycle = 1 no longer power-cycles the Bluetooth module after every wake: the 10.10.5 cycle (19:50:13, radio
//      back 19:50:27) dropped the AirPods, which reconnected at 19:50:47 and then went silent. Now the module is cycled
//      only when it, or its HCI controller, is still missing 8 s after the wake (the 1.5.8 check); BtWakeCycle = 2
//      keeps the old cycle after every wake.
//    - thermal guard: clock modulation toggled every 5 - 10 s (02:00:26 "92 C ... 25 %", 02:00:32 off, 02:00:37 93 C;
//      40 events against 12): single spiky EC CTMP reads moved the guard sensor across the "face value" line (one read
//      at 88 counts 78, one at 89 counts 89). The guard (and the P-state limit, which uses its sensor) now takes the
//      median of the last 3 CTMP reads (history cleared on wake), and modulation stays on at least 20 s once engaged.
//      Once a read counts at face value it keeps doing so until 3 C under that line (reads hovering at 88 / 89 C).
//    - "throttle" names what holds the limit (cores, sensor, or the 10 s hold after a slow-down): "full speed again
//      below 78 / 85 C" with the cores at 76 C was the sensor beside the processor (CTMP at face value) holding it.
//    - EC RAM 0xFE is SSDT-RADIO v7's saved radio choice: the optional sleep trace no longer writes it (no GPU state).
// 1.5.35 (3 Dec, idle fan on 10.11: 3329 rpm at 58 C, 10.9.5 0 rpm at 37 C):
//    - the fan speed is the EC firmware's own table (EC 0x55 from CTMP EC 0x58 and the GPU EC 0x59), the same on every
//      OS X: 3329 rpm is its level 2 (period 295), which 10.9.5 also gives at CTMP 71 (27 Nov 02:40 bundle). 10.11 runs
//      hotter at rest: tsc-running-pct read 100 in all four 10.11 bundles (91 on 10.9.5), but all four 10.11 bundles
//      were taken under load; C3 / C4 at idle unverified. The GeForce stays at 275 / 550 / 199 MHz (168 / 337 / 100 on
//      10.9.5, GPUMetaState 1 vs 3), and CTMP
//      reads 11 - 15 C above the cores, so the firmware holds level 2 with the cores cool.
//    - idle fan curve: while the cores are at or below "IdleFanC" (58 C), the GPU at or below 62 C and CTMP at or below
//      GuardFanC - 8 for 30 s, the regulator is held one level under the firmware's level 2 or 3 (level 2 -> 1, about
//      2800 rpm; 3 -> 2). It lets go at once at cores IdleFanC + 6, GPU 66 C, CTMP GuardFanC - 4, a firmware level
//      above 3 or below 2, the guard's fan floor (never below a minimum: menu bar app, F0Mn / F0Tg), and 60 s after
//      start or wake; then the firmware has the fan again (its own step-down still stops it). Level 0 stays the
//      firmware's choice (ACSM.FANL takes 1 - 4 only). The guard (88 / 82 / 95 / 80) and the floors are unchanged and
//      always win. Off: IdleFanC = 0 or boot-arg -smc5920g-noidlefan. Property "fan-idle".
// 1.5.36 (3 Dec, GeForce 8600M GS on 10.8 - 10.11: AGPM-5920G 1.0.4 runs AGPM with the MacBookPro5,1 GFX0 profile, but
//    ACPI_SMC_PlatformPlugin's own "SMC_GPU_sensor_Control_Loop" for MacBookPro4,1 keeps running beside it and pulls the
//    card back: state 0 (450 / 900 / 399 MHz) only at 80 % busy and above, never under state 1 (275) on AC; 77 % busy
//    sat at 275 MHz):
//    - GPU clock guard. Every tick (the 1 s timer, nothing faster) the accelerator's PerformanceStatistics "GPU Core
//      Utilization" (1e7 = 1 %) gives the idle %, and AGPM's MBP5,1 bands on it give the state the card should be in:
//      Threshold_High 57 / 65 / 82 / 100, Threshold_Low 0 / 68 / 75 / 95. A slower state after 3 ticks in a row above
//      High[state] + 5 (62 / 70 / 87: without the gap a steady 40 - 46 % load flipped 0 / 1 every 4 s); a faster one at once below Low[state], but only as far as the faster state would keep it (idle at
//      or under High[faster]: the MBP5,1 table has Low[1] 68 above High[1] 65, which would ping-pong 0 / 1 / 2).
//      State -> core clock 0 = 450, 1 = 275, 2 / 3 = 168 MHz (54 of 54 log bundles). When the decoded core clock
//      (gpu-core-mhz) is more than 15 % off the state's clock, the state is re-asserted as aggressiveness type
//      0xE0014001 (value = state, 0 fastest), at most every 2 s and 10 times a minute: through IOPMrootDomain (the
//      platform plugin's path) when its record for the type differs, else straight to the GeForce's framebuffers
//      (AGPM's path): the root domain drops a value equal to its record without telling anyone (xnu
//      handleAggressivesRequests), and that is the usual case here (AGPM moved the card, the record is the plugin's).
//      The framebuffer send runs from a thread call, never under the workloop gate (willSleep waits on the gate), and
//      sleep cancels it without waiting. Never a faster state while the band itself is still stepping down behind a
//      card AGPM already slowed (that pushed the card back up at every burst end). Never before the WindowServer
//      resource exists. One log line a minute at most.
//    - never state 0 with the GPU at 90 C or more, the thermal guard's modulation or fan floor engaged, or the CPU
//      P-state limit holding: state 1 at the fastest then.
//    - only on Darwin 12 - 15, model MacBookPro4,1 (or board-id Mac-F42C89C8 / Mac-F42C86C8), a 10de:0407 / 0425 card
//      and AGPM running (an AGPMController or a gpu-control nub); otherwise nothing at all. Not after a sleep until 30 s
//      after the wake. No power assertion, no timer of its own. Off: GpuGuard = 0 or boot-arg -smc5920g-nogpuguard.
//      Properties gpu-guard (what it does or why not), gpu-guard-target, gpu-guard-asserts, gpu-busy-pct.
//      Not in the Leopard (SMC5920G_LEO) build.
// 1.5.37 (3 Dec 10.9.5 perf log: the guard sawtoothed, 2 s at 2500 MHz then about 20 s at about 870 MHz with the cores at
//    only 69 C, some 57 % of the throughput lost): the clock modulation came in long before the P-state limit had done
//    its work (the no-plugin stand-in at PLimitHotC + 2, a predicted temperature from one spiky rise, 10 s at the last
//    step at GuardC - 2) and then held 20 s whatever the temperature did. Now:
//    - the P-state limit climbs a ladder, steps 1 -> 2 -> 4 -> 6 (capped at PLimitHot), one rung per hot sample (cores
//      at PLimitHotC, or the guard sensor at GuardC - 2 every 4 s, every 2 s at GuardC or climbing fast near it);
//    - clock modulation only at GuardC (95 C) and up on the guard temperature, and only on the ladder's last rung, or
//      with no P-state limit to use (no platform plugin, failed calls), or 2 C past GuardC (then 25 % at once);
//    - the rise trigger (act on now + 2 x the rise per second) takes the median of the last 3 per-second rises and is
//      armed from "GuardRiseC" (88 C) or GuardC - 7, whichever is lower (1.5.37b: TJ90 GuardC 86 -> 79);
//    - 1.5.37b: on a TJ90 EC (cut at 90 C) modulation from GuardC without waiting for the ladder; a bad EC read while
//      CTMP counts at face value does not count toward a release;
//    - release on temperature with hysteresis instead of the 20 s hold: the modulation steps back one stage (25 % ->
//      50 % -> off) after "GuardRelN" (5) samples in a row under the stage's threshold - "GuardRelC" (4 C), i.e. under
//      GuardC - 2 and then under GuardC - 4; the P-state limit steps back one rung after "PLimitRelN" (3) samples in a
//      row (2 s each) with the cores at or under PLimitCoolC and the sensor 6 C (cool mode 4 C) under GuardC, two rungs
//      when the cores are 10 C under PLimitCoolC. A warmer sample starts either count over.
//    - GuardC is taken only up to 100 C (25 % from 102), under the EC's and the processor's 105 C.
//    The fan floor, the GPU guard's inputs (guardStage, guardFan, plimitWant), cool mode and the sleep release are
//    unchanged. Same 1 s tick, no new timer.
// 1.5.38 (3 Dec logs, 1529s build: 149 throttle events in 2 h of light use, straight to 25 % on the EC sensor plus its
//    rise): thermal guard v2.
//    - speed limiting (P-state ladder and clock modulation) decides on the hottest core only. The EC sensor (CTMP,
//      median of 3) still sets the fan floor and is a backstop only: 50 % at "GuardEcC" (97 C), 25 % at + 2. Where the
//      EC cuts at 90 C the backstop is at 86 C and the modulation does not wait for the ladder (as 1.5.37b);
//    - one stage at a time, 0 -> 1 -> 2, at least "GuardStepS" (5 s) after the last stage change; the P-state ladder
//      climbs at most one rung per GuardStepS too (it is evaluated every 2 s, so 6 s);
//    - release 6 C ("GuardRelC") under the stage's threshold (cores and, while it counts, EC) for 3 samples in a row
//      ("GuardRelN", 1 s each), one stage back at a time;
//    - the rate-of-rise forecast runs on the cores and never below 88 C ("GuardRiseC" is taken from 88 up);
//    - every stage change is logged on one line with the duty cycle (at most 6 lines a minute; the next line says how
//      many were not logged). Same 1 s tick, no new timer, no power assertion.
//    Review (same version): the EC is what cuts the power, so the backstop has its own rate-of-rise forecast (median
//    of the last 3 per-second rises of the EC median, armed from GuardEcC - 7; acts on now + 2 x the rise) and goes to
//    the stage it asks for at once (GuardStepS paces the cores only). The EC also climbs the ladder from GuardEcC - 3
//    and holds it while over GuardEcC - GuardRelC, and its modulation waits for the ladder's last rung unless it is at
//    GuardEcC + 2 or rising (not on a TJ90 EC, nor in the Leopard build, whose ladder does not see the EC). A bad core
//    read neither counts toward a release nor resets the count and keeps the last guard-temp (after 10 in a row the
//    cores no longer block a release). GuardEcC is taken only up to 100.
// 1.5.39 (3 Dec, sweep A-SMC-1 / A-SMC-2): fewer registry writes and EC reads, nothing else changes.
//    - numbers that rarely move (cpuN-perf-ctl / -ida-sec / -mhz-max / -ratio-x10, cpu-ratio-x10, cpu-vid, cpu-tcc-sec,
//      cpu-prochot-sec, tsc-running-pct, gpu-core / shader / mem-mhz) and the cpu-therm-status / gpu-clk-regs blocks
//      are set only when they change (pubNum; the cache is cleared at wake). The every-10 s second copy of
//      ec-cpu-temp, gpu-temp and ec-gpu-temp is gone (the every-2 s on-change publish already sets them).
//    - wlan-radio / bt-radio come from the EC 0x60 byte radioGates reads anyway (5920G DSDT EC0 field: bit 6 WLST,
//      bit 7 BLTS, exactly what SSDT-SENS RFEC returns); RFEC only when that read fails, and in setRadio's check.
//    - EC 0x51 (backlight level) every 2 s instead of every second; ecLive reuses this tick's 0x51 / 0x58 (TCPU) /
//      0x60 and the last tick's 0x59, and reads only 0x40 / 0x43 / 0x4C / 0x54 / 0x77.
//    - "SMCBatteryManager tried again" is logged once per boot; the found / not found line gives the count.
//    Thermal guard unchanged. Same 1 s tick, no new timer, no power assertion.
// 1.5.40 (3 Dec, trackpad review: 4 - 5 ms between every PS/2 byte on 1.5.39, 1 - 2 ms on 1.5.35). The code audit of
//    1.5.36 - 1.5.39 found no new EC traffic (about 7.9 EC byte transactions a second in 1.5.35, about 6.5 in 1.5.39),
//    no new interrupts-off section and no new timer, so nothing in what the driver does is changed. New: one always-on
//    measurement, "irqoff-ec" (this tick and the boot maximum, in us): the longest interrupts-off window this driver
//    opens (sensor rendezvous, HPET sample, WLAN LED GPIO, EC port-2 trace writes) and the longest single EC
//    transaction it makes (ECRB, TCPU, FANS, FANL / FANA, RFEC), the EC transaction count, and the longest GPU guard
//    framebuffer send (1.5.36). "irqoff-us-max" / "ec-us-max" carry the boot maxima as numbers. Two clock reads per
//    measured section, one registry write a second; no new timer, no power assertion, thermal guard unchanged.
//    Review (same version, counters only):
//    - an interrupts-off window is timed inside it (clock read after the disable and before the enable), so a
//      preempted thread and the interrupts that were waiting no longer count. The rendezvous is max(exit) - min(entry)
//      of the per-core clock reads in readCoreTemp;
//    - the EC port-2 trace writes (crumb) have their own maximum, "irqoff-trace-us-max", and are not in "irqoff-us-max"
//      or the per-tick number;
//    - the EC number is the time of whole ACPI method calls on a thread that can be preempted (interpreter, locks and
//      the EC itself), so the string gives the per-tick sum ("ec-us-sum", boot maximum "ec-us-sum-max") and the count
//      is "ACPI EC calls" (one FANS is about 5 EC reads). ECDM and RFAR are timed too;
//    - cumulative per-tick buckets, "irqoff-ec-buckets": interrupts off < 50 us / 50 - 500 us / 0.5 - 2 ms / > 2 ms
//      and EC sum < 2 / 2 - 10 / 10 - 50 / > 50 ms (set when an upper bucket moves, and once a minute);
//    - the root-domain setAggressiveness of the GPU guard is timed as well ("GPU root"), with the guard's asserts in
//      the last full minute beside it. Neither send waits for the NVIDIA driver's reclock, so a low number does not
//      clear the guard: -smc5920g-nogpuguard is the test;
//    - "irqoff-ec" is set only when its text changed; read-and-zero is one atomic exchange; the buffer is 192 bytes.
// 1.5.41 (10 Dec, owner's logs of 1.5.40 on 10.5.8 / 10.7.5 / 10.8.5):
//    - "ec-us-max" was 2004819 us on every Lion boot and 2003250 us on every 10.8 boot. The only timed call that is
//      255 EC transactions under EC0.MUT1 in one ACPI method is ACSM.ECDM, made once per boot at tick 10, and it has
//      failed on every log since 1.5.25 (kIOReturnError / BadArgument, then the byte sweep read all 255 bytes). The
//      snapshot is now the 1.5.25 byte sweep (16 ECRB a tick) and ECDM is not called. New "ec-us-max-call": the method (with
//      its argument for ECRB / FANL) and the awake seconds since boot (mach_absolute_time stops in sleep) of the call
//      that set "ec-us-max" (set with it only).
//    - "tsc-hpet-khz": the arithmetic is right on both builds (i386 code checked); the reading is the share of time
//      the TSC ran (the Penryn TSC stops in C3 / C4, see 1.5.18), so a value below 2500000 is not a fault.
//    Same 1 s tick, no new timer, no power assertion, thermal guard unchanged.
// 1.5.42 (10 Dec, owner's logs of 1.5.41 on 10.11.6 and other systems booted from the same EFI: "ec-us-max" 2074327 us,
//    "ec-us-max-call" = "ECRB 0x60 at 1 s"): that call is start()'s pollRadios -> radioGates, the first EC read of the
//    boot, made about 1 s after boot while the EC driver was still starting. SSDT-SENS EC0.ECRB / FANL / FANA / FANS /
//    ACSM.TCPU / RFEC all return at once while \_SB.ECOK is 0 (only EC0._REG(3, 1) sets it, when an EmbeddedControl
//    handler is installed), so the 2 s is not an AML timeout on a missing region: ECOK was already 1 and the EC
//    transaction itself (or EC0.MUT1, which _REG holds for its own EC writes and WMID.PHSR) stalled inside the EC
//    driver's start, before AppleACPIEC was published.
//    - EC readiness gate: no ACPI method that touches the EC (ECRB, TCPU, FANS / FANL / FANA, RFEC, RFAR, RFST, RFSW,
//      RFCY, ECDM) runs before "ready". Ready = the first 1 s tick after the AppleACPIEC service is published (IOService
//      publish notification; nothing waits in start()) with \_SB.ECOK = 1 (a plain Name, reading it never touches the
//      EC; a DSDT without it counts as 1), or 30 s after boot whatever the notification / ECOK say. Until then the
//      ticks keep their previous values (radio bits, fan, EC CPU / GPU sensors, backlight level), the EC RAM snapshot
//      waits (first ready tick from tick 10 on) and lateInit (power log, EC 0x63, sleep trace, previous record) waits.
//      The thermal guard keeps working on the cores' own digital sensors (MSR 0x19C): it uses the EC CTMP only when it
//      reads 30 - 125 C, and it stays 0 until the EC is ready.
//    - "ec-ready": "waiting ..." from start, then "<s> s after start (AppleACPIEC)" / "(fallback, no AppleACPIEC)" /
//      "(fallback, ECOK still 0)". "ec-us-max" / "ec-us-max-call" unchanged (they now start with the first gated call).
//    Same 1 s tick, no new timer, no power assertion, no blocking wait.
// 1.5.43 (owner's logs: 86 - 97 C under load on 10.8 / 10.9 / 10.11 / 10.5.8, the guard stepping the speed limit and
//    the clock modulation while the fan sat at 4199 / 4582 RPM):
//    - Fan first: the guard's fan floor (level 4, the top level the EC has) also goes on as soon as any clock step is
//      wanted or active: a guard stage asked for or held, a P-state limit step on (plimitWant), or the cores at
//      PLimitHotC (or the EC on GuardEcC - 3) where the speed-limit ladder climbs (with the limit in use). When it goes
//      on, fanControl() runs at once (FANL 4), before the stage reaches the MSR (next tick) and before plimitSync runs
//      later in the same tick. It comes off only with no clock step left and the old hysteresis (GuardFanC - 8).
//      No temperature line changed.
//    - Quieter logs: the first line of each kind (guard stage / modulation, guard fan floor, CPU speed limit, platform
//      plugin) as before, then at most one "guard: N <kind> changes in the last 60 s, now X" line a minute per kind.
//      The ioreg counters (guard-events, guard-seconds, plimit-*, throttle) are unchanged and exact.
// 1.5.44 (owner's perf files: the fan flat at 4199 RPM in the capped 10.8 run, 4593 RPM at 93 C on 10.9, 4582 at 87 C
//    on 10.5.8, 4219 on Lion). 4593 / 4582 RPM is a tach period of about 214, faster than the top level's window in
//    either table (level 4: periods 240 - 229 = 4096 - 4293 RPM in table A, 243 - 223 = 4045 - 4408 in table B), so it
//    is not a level ACSM.FANL can ask for: FANL takes 1 - 4 (SSDT-SENS refuses anything else), EC 0x5E is an index into
//    5-entry window tables (0 - 4) and "fan-level-rpm" is those 4 windows as 8 numbers (low, high per level), not more
//    levels. The faster step is the EC firmware leaving its regulator (most likely full PWM duty on its own critical
//    path), and which byte or temperature starts it is not known yet, so the fan levels are unchanged and 1.5.44
//    adds a trace (and the two fixes below):
//    - "fan trace:" one line per fan poll (2 s) while the guard holds the fan floor or the fan runs above the level-4
//      window: RPM, tach period, the window's top, EC 0x55 / 0x5E / 0x63 / 0x60 (ACSM.FANS), the last FANL sent and
//      the held level it replaced and how long ago, the floor level, cores, EC sensor, guard stage and speed limit.
//      Every 10th line also EC RAM 0x50 - 0x6F (32 ECRB reads), to find the PWM duty byte. 900 lines a boot, then
//      every 10th line only.
//    - Checked, unchanged: while the EC readiness gate is shut (first seconds of a boot) the guard still runs on the
//      cores' DTS (MSR 0x19C via the per-tick rendezvous): the modulation stages, the speed-limit ladder and guardFan
//      all work from cpuDie; the EC inputs stay 0 and never count. The fan floor itself is an EC write, so it is
//      applied by the first fan poll after the gate opens (pollFanEc -> fanControl with guardFan already set).
//    - EC gate fix (on request,
//      ioreg: AppleACPIEC under EC0 "!registered, !matched, active"). AppleACPIEC never calls registerService, so
//      1.5.42's publish notification never fired and every boot ran 30 s without EC reads or a fan write. The gate is
//      now polled in the 1 s tick: open when the EC0 nub (IOACPIPlane path, else the PNP0C09 nub) has a client whose
//      metaCast("AppleACPIEC") is non-null, the nub's getBusyState() is 0 and \_SB.ECOK is 1 (a DSDT without it
//      counts as 1); 30 s fallback kept. Log: "EC ready N.N s after start (AppleACPIEC attached, ECOK=1)". No notifier.
//    - Thermal guard (owner's perf runs: 2500 MHz at 90 C, 12x, 10x, back to 12x, the cores 80 -> 89 C in 1 s and the
//      rise forecast took that for a runaway: 50 % duty for 4 s at 76 C; 6 speed-limit and 6 fan-floor changes a
//      minute; the fan dipped to 3737 - 3870 RPM mid-load when the floor was dropped). Trip temperatures unchanged:
//      (a) no rise forecast (cores and EC) for 3 s after the guard itself let the clock go faster (speed limit
//          raised, modulation released, or on 10.5 PLimitSync-Leopard's limit seen going down); those rises are
//          stored as 0, so the median needs fresh rises after that;
//      (b) the speed limit comes back one P-state at a time (was a ladder rung, 2 at once 10 C under the band), at
//          least 5 s after the last change and PLimitRelN cool samples; modulation steps back at least 5 s after the
//          last stage change;
//      (c) clock modulation only on the absolute lines (cores GuardC / + 2, EC GuardEcC / + 2), never on a forecast
//          alone; the forecast now only takes the fan floor early (fan first, still before any clock step);
//      (d) the fan floor stays at least 60 s after the last second anything needed it;
//      (e) 10.5: a modulation stage is held at least 10 s and GuardRelC is at least 3 C (both builds). The P-state
//          limit on 10.5 is PLimitSync-Leopard's: its 1.1.1 holds each sent limit 10 s (band 88 / 82 C, 6 C), so
//          this kext adds nothing there.
// 1.5.44b (same version 1.5.44; owner's 10.9.5 log of the 1.5.44 zip: peak 97 C, 2 guard events, one stage line; text
//    "fan floor level 4" with fan-floor-level 0 in ioreg; 4593 RPM at 84 - 89 C over F0Mx 4400). Fan control unchanged:
//    - guard log: the quiet policy is per 60 s window, not per boot. The first change of each kind in a window is logged
//      in full and opens it; the rest are counted and the window closes after 60 s with one summary line ("thermal
//      guard: N more ... change(s) in the last 60 s, now ...") when it counted any. 1.5.43 logged the first change of
//      each kind once per boot, so every later stage line was only a count. Always in full: every modulation stage
//      entry (0 -> 1, 1 -> 2), the fan floor taken and released (released had no line at all), and the speed limit
//      starting and ending. Nothing is dropped: each change is a full line or counted in exactly one summary;
//    - fan floor keys: fanFloorUpdate (fanControl, every fan poll and each guard floor change) publishes the floor in
//      force: fan-floor-level / fan-floor-rpm (0 when none is in force), fan-floor-since (seconds after start when this
//      floor began, 0 = none) and fan-floor (level, since, why, or why it is not in force). The thermal-guard text uses
//      the same string and is republished when the floor changes. Before, the guard's floor was set only inside
//      fanControl and fan-floor-rpm carried the SMC request (0 with the guard's level 4);
//    - FanMax (F0Mx) 4600 RPM (was 4400), and raised at run time to the fastest RPM read on two polls in a row (rounded
//      up to 50, never over 1.5 x level 4's top): log "fan: N RPM measured, FanMax (F0Mx) A -> B RPM", key fan-max-rpm;
//    - GPU guard: its log line said "(N so far)" (boot total) and irqoff-ec said "gpu-asserts N/min" (last minute);
//      both now give the boot total, the same number as gpu-guard-asserts, and the last full minute beside it;
//    - ec-ram-source no longer says "ECDM not used (1.5.41)".
// 1.5.45 (owner's 10.8 / 10.9 / 10.11 logs of the 1.5.41 - 1.5.43 binaries, checked against 1.5.44b in guardsim):
//    - speed-limit ladder (10.6+; on 10.5 the limit is PLimitSync-Leopard's): 16 changes in 7 min on 10.8, 31 lines in
//      13.5 min on 10.11, and 1.5.44b still stepped back after 6 s. A step toward full speed now needs the step held
//      30 s since the last change (either way), PLimitRelN samples in a row at least 3 C under its trigger (cores:
//      the lower of PLimitCoolC and PLimitHotC - 3; EC: GuardEcC - 3 - max(3, GuardRelC - 3), i.e. at most
//      GuardEcC - 6), one P-state at a time. Only with the cores more than 10 C under PLimitHotC and the EC more than
//      10 C under GuardEcC - 3 does the old 5 s spacing apply. Stepping down for heat is unchanged (at once, one rung
//      per GuardStepS); the sensors driving the ladder are unchanged;
//    - fan floor log: 1.5.44b's 60 s window never applied to the floor lines (they are always in full) and a guard
//      take / release was logged even when no floor came into or out of force (no fan control, EC not ready, or the
//      menu bar app's level 4 already there: nothing written). The line is now written only when the floor in force
//      (fan-floor-level) changes; the guard's state stays in the thermal-guard and fan-floor keys;
//    Same 1 s tick, no new timer, no power assertion.
// 1.5.46 (owner's 10.8.5 bundle 100949 / perf 100308 on 1.5.43: the guard bang-bangs under a two-core load, ~3 s at
//    2500 MHz to 90 - 97 C, then 25 % duty (857 - 890 MHz measured) for 6 - 8 s down to 70 C; a FANL write stalled the
//    EC 2 s). Judged in guardsim's closed-loop mode, a plant fitted to that trace (see guardsim/fit.py, NOTES.md):
//    - clock step before fan: the guard's modulation duty is written to every core in the tick it is decided
//      (odcmApply, a rendezvous right after thermalGuard; before, the next tick's readCoreTemp wrote it ~1 s later),
//      plimitSync follows, and only then the fan: the guard's floor (FANL 4) and the fan poll (FANS, FANL) moved from
//      ahead of the guard to after the clock steps of the tick. A FANL that takes over 100 ms is logged with its
//      time ("fan: FANL n took N ms"). No thread_call: ACPI evaluations are serialised, so a stalled FANL on another
//      thread would hold the next tick's TCPU read just the same;
//    - finer modulation: duty levels 87.5 / 75 / 62.5 / 50 % for the cores' band and 25 % (1.5.45's stage 2) for
//      emergencies. At GuardC: 87.5 % (50 % at once when the EC is already within GuardRelC of GuardEcC), one level
//      deeper every 2 s while still at or over the line, at once to 50 % when rising 3 C/s or more at the line (or
//      within 3 C of it while already modulating), at GuardC + 2 at least 75 % (50 % with a warm EC) and one level a
//      second after that down to 50 %, 25 % GuardStepS later if still there. While modulating lighter than 50 %, the
//      EC at GuardEcC - 2 (or forecast at GuardEcC and rising) takes one more level every 2 s, so the backstop is
//      seldom reached. The EC backstop itself is unchanged (GuardEcC: 50 % at once, GuardEcC + 2: 25 % at once), as
//      are GuardC, GuardEcC, PLimit* and the fan floor's lines;
//    - slow release: one level back toward full speed at a time, each after 10 s (at least GuardRelN samples) with the
//      cores at least max(6, GuardRelC) C under GuardC and the EC more than 3 C under GuardEcC; once the EC backstop
//      has fired, also the EC under its release line as before (GuardEcC - GuardRelC, + 2 at 25 %). When the
//      platform plugin's limit has gone deeper since the last level change, the duty gives back as many levels at
//      once (the clock limit then carries the cut; Leopard: only 10 s after the last change). 1.5.45 let go of 50 %
//      in one step, and held a stage the cores had asked for until the EC was 6 C under its trigger even when the
//      EC never reached it (the EC reads ~12 C over the cores under load, so that pinned the modulation on);
//    - guard-stage keeps 0 / 1 / 2 (off / 50 - 87.5 % / 25 %); new key guard-duty (per mille: 1000 = no modulation,
//      875, 750, 625, 500, 250); speed-cap-mhz, throttle and thermal-guard give the duty in force. Modulation on and
//      off are always full "thermal guard: stage a -> b, clock X -> Y duty" lines (the 60 s summary only counts the
//      steps in between), and guard-odcm is read back in the same tick as the stage, so the two can no longer
//      disagree for a tick (the Mac saw odcm 0x1818 with stage 0).
//    Same 1 s tick, no new timer, no power assertion.
// 1.5.47 (review of 1.5.46, and the owner's 10.8 FANL stall: exactly 2.00 s, twice, on the first FANL after the
//    firmware had the fan, which looks like a fixed AppleACPIEC transaction timeout):
//    - an EC that is not ready yet (reads 0 for ~30 s after every boot here) or the 4 s blank after a release step
//      counts as warm: modulation starts at 50 % as in 1.5.45, not 87.5 % (Leopard sim: EC 98 -> 100 C, 102 -> 103 C);
//    - Leopard: no give-back of duty levels for the speed limit (swap 0). PLimitSync-Leopard lets its own limit go on
//      the cores alone, so both brakes came off together with the EC still at 93 C; one level per 10 s only now;
//    - x64: the give-back counts only P-state steps that really lower the clock (not rung 1, 2501 -> 2500, the IDA
//      step), one duty level per such step at most; the comment no longer says a step takes off as much as a level;
//    - sleep: odcmApplied goes to 0 with guardLvl (the first duty after the wake reaches the MSR in its own tick);
//    - fan writes (fanWrite): EC0.MUT1 probe (ACSM.FANM), then ECRB 0x5E (no write when the EC already holds the
//      level), then the write alone (ACSM.FANW, SSDT-SENS 0x3502; FANL on an older SSDT), each part timed. Every write
//      over 100 ms is logged with its three parts; after a part over 1 s no other fan write in that tick, a failed one
//      is retried the next tick. The read-back is ECRB 0x5E on the next tick ("fan: level n read back ..." when it is
//      not the level sent). FANL stays in the SSDT for older builds; the write still comes after the tick's clock step;
//    - ec-calls-10s: ACPI EC calls per second over the last 10 s, with the awake seconds since boot, to line up with
//      the trackpad's trip lines; logged ("EC calls ...") for a 10 s window with a second of 100 ms or more of EC
//      calls or 30 calls or more (300 lines a boot, then every 10th).
//    review of 1.5.47: no 10 s step back lighter than 50 % while the EC has not read yet (it reads 0 until its
//      first good read since load); a slow FANM / ECRB no longer stops the write in progress, only later fan writes in that tick
//      (logged "next tick", not FAILED); the sleep hand-back is FANL alone again (one EC transaction).
//    Same 1 s tick, no new timer, no power assertion; GuardC, GuardEcC, the EC backstop and every trip point unchanged.
// 1.5.48 (reviews of 1.5.46 / 1.5.47: the finer duty levels and the slower release ran hotter than 1.5.45 in a 40 C
//    room, 90 s heavy / 30 s idle, EC not ready with GPU heat, a 35 C room, and on Leopard a stale EC with GPU heat):
//    - the thermal guard is 1.5.45's again, in every decision and in its timing: modulation entry, the 50 % / 25 %
//      stages, GuardStepS pacing, the release (GuardRelN samples GuardRelC under the stage's lines, GuardDwellS), no
//      give-back for the speed limit, and the duty written to the MSR by the next tick's rendezvous (1.5.46's
//      same-tick write, odcmApply, is out: on its own it gave higher peaks than 1.5.45 in 57 x64 / 259 Leopard of 3000
//      simulated random runs). guard-stage, guard-duty and speed-cap-mhz now give the duty in force, the one that
//      rendezvous wrote and read back (guard-odcm), so the keys agree in every tick (the Mac saw odcm 0x1818, stage 0);
//    - kept from 1.5.47 (none of it changes a guard decision): the fan after the tick's clock steps, fanWrite (FANM,
//      ECRB 0x5E skip, FANW, next-tick read-back, parts over 100 ms logged, a part over 1 s puts off only later writes
//      in that tick, "next tick"), SSDT-SENS 0x3502, ec-calls-10s and its log rule, guard-duty, and modulation on / off
//      always logged in full;
//    - ec-slow-calls: ACPI EC calls over 500 ms since boot;
//    - logs say "sensor n/a" before the EC has read (it reads 0 for ~30 s after boot), not "sensor 0 C";
//    - not in: T8 (x64: the speed limit two real rungs down when modulation starts, from the 10.8 trace). In the
//      simulations it let modulation go earlier and ran the EC hotter than 1.5.45 (40 C room 94 -> 98 C, EC drop with
//      GPU heat 102 -> 107 C). Leopard never had it (the limit there is PLimitSync-Leopard's; this kext only reads it).
//    review of 1.5.48: the guard's fan floor and the hand-back are one FANL again, as in 1.5.45 (fanWriteL: no FANM, no
//      ECRB 0x5E skip, no next-tick read-back, never put off): with the EC stalling, fanWrite's extra calls held the
//      timer longer than 1.5.45 in the guard's ticks and moved later ticks (higher peaks in a stall simulation). The
//      floor is always written, never skipped on 0x5E (the firmware's own level 4 there is not a held override).
//      fanWrite's timed parts stay for the idle curve; no read-back in a tick with the guard's floor on or due; sleep
//      clears guardFanDue and fanSlowTick.
//    Same 1 s tick, no new timer, no power assertion; GuardC, GuardEcC, the EC backstop and every trip point unchanged.
//  1.5.51 (1.5.50 was a test build, never shipped): the fan level goes to EC RAM 0x5E through EC host port 2
//    (0x6C command 0x08 + data 0x5E = address, command 0x06 + data = level: the same port-2 RAM routine 0x97F4 the sleep
//    trace has used since 1.5.2) on Darwin 12-15, where every AppleACPIEC write stalls about 2.0 s (10.8.5 / 10.9.5 logs,
//    395 writes; reads stay fast, none slow on 10.5.8 / 10.6.8 with the same binary). ACSM.FANW / FANL only set XFAP
//    (EC 0x5E) under MUT1, and the firmware's RPM regulator reads 0x5E on every pass, so the byte and its effect are the
//    same; it just lands at once instead of after the stall. Each write is read back in the same call (ECRB 0x5E, an
//    ACPI read); a port timeout or a read-back that is not the level falls back to FANW / FANL in the same call, which
//    is exactly the 1.5.49 path. 3 port timeouts (pm2Dead, shared with the sleep trace) or 3 read-backs in a row that
//    miss turn the port-2 route off for the boot. No guard decision, trip point, tick or timer changes: the write is
//    never put off, only faster. Darwin 9-11 keep the ACPI path. Off with FanPort2 = 0 or -smc5920g-nopm2fan;
//    "fan-write-path" on the node says which route is in use.
//  1.5.52: fan stall warning, read only (no write, no guard change): three fan polls in a row with no tach pulse
//    (EC 0x5C/0x5D period 0) while the EC holds a running level (0x5E 1-4) and the cores are at 60 C or more log
//    "fan: no tach pulse ..." once and set "fan-stall" = true on the node (Collect Logs / the pane read it); the first
//    pulse clears it. Level 0 (firmware stopped the fan) is never a stall.
//  1.5.53: logging only (no write, no guard, trip point, tick or timer change). (1) "heartbeat:" line on the existing
//    1 s tick (no new timer, so idle sleep is unchanged): every 10 min on RELEASE, every 60 s on DEBUG, and at once
//    when AC power is plugged or pulled (checked every 30 s from AppleSmartBattery): uptime, AC, battery %, charging,
//    cores, EC sensor, fan RPM / level, guard stage, P-state limit. A boot that ends with no shutdown now shows how
//    long it ran after the last line and whether it was on battery (10.9.5, 16 Dec 02:21). "heartbeat" on the node.
//    (2) the "fan trace" lines (900 a boot + every 10th, with an EC 0x50-0x6F read every 10th) only on DEBUG or with
//    boot-arg -smc5920g-fantrace / FanTrace = 1 (deep pass 2: 3,901 lines a boot on RELEASE). (3) a fan floor taken
//    while the EC gate was still shut is logged when the gate opens ("now in force").
//  1.5.54: DVD wake stall (1530l log pass, 17 Dec: SL / Lion / ML wakes wait 100 s on IOSCSIPeripheralDeviceType05
//    setPowerState, "IOATAController device blocking bus"). The ICH8M PATA function (D31:F1, MCFG 0xE00F9000, checked
//    vendor 8086 class 01 01) has its timing set in config 0x40-0x57: IDE_TIM 0x40 / 0x42 (bit 15 = the channel's
//    decode enable: off, the status port reads 0xFF = BSY, exactly "device blocking bus"), SIDETIM 0x44, SDMA_CNT 0x48,
//    SDMA_TIM 0x4A, IDE_CONFIG 0x54. These are not in the PCI header that the OS restores; the BIOS S3 boot script
//    must, and the driver reprograms only the timing fields, never the decode bit (Linux ata_piix does the same). So:
//    snapshot at WillSleep (what the driver runs with), read at IOPlatformWakeAction (before any driver wakes) and, on
//    Darwin 10-14 only, write back the defined registers (0x40, 0x42, 0x44, 0x48, 0x4A, 0x54) if any differ and the
//    function answers. Off with PataRestore = 0 or -smc5920g-nopatarestore (then it only logs). Logged after the wake
//    ("PATA 0x40-0x57 at sleep ..., at wake ..., restored") and "pata-timing" on the node. Unproven: the log decides.
//  1.5.55 (review of 1.5.54, logging only): the wake action records its own outcome for the wake it ran in (none /
//    same / not answering / different, restore off / restored) and the wake line prints that, instead of comparing all
//    24 bytes after the fact (a reserved byte, a 0xFF read or a stale snapshot no longer read as "put back").
//  1.5.56 (17 Dec 2026, owner: Mac-like hibernation on the 5920G "despite the OpenDuet"; "do that small change"; "any
//    other improvements to smc5920g kext to facilitate better hibernation support?"). OpenDuet's NVRAM lives in RAM and
//    reaches the ESP (nvram.plist) only when the OC logout helper saves it, so OpenCore can resume an image only when
//    "boot-image" is in that file. 10.6 - 10.9 leave boot-image in NVRAM after a wake (the hibernate-policy daemon keeps
//    a copy and saves it); xnu 10.10+ removes it at every wake (IOHibernateSystemPostWake), so nothing ever saved it.
//    SMC5920G now joins the power tree under IOPMrootDomain (states off / on, nothing held: setPowerState answers at
//    once). xnu sets boot-image and the root domain's IOHibernateRTCVariables in IOHibernateSystemSleep, before any
//    power child drops (10.6: disk_sync_callout; 10.7+: willNotifyPowerChildren), so at setPowerState(off):
//    - "hibernate-boot-image" = a copy of boot-image, kept after the wake for the daemon (all OS versions);
//    - the 44-byte image key (AppleRTCHibernateVars, 'AAPL') is copied; at IOPlatformSleepAction (boot CPU, all drivers
//      asleep, interrupts off) CMOS 0x80 - 0xAB is compared with it and, if AppleRTC did not put it there, written by
//      SMC5920G and read back. The CMOS map (nine dumps) has no BIOS setup token in 0x80 - 0xAB and no checksum over it.
//      An NVRAM copy would not help here: OpenDuet's NVRAM is gone once the power is off.
//    - IOPlatformWakeAction: PM1_STS / GPE0_STS (what woke it: RTC_STS bit 10 = timer, PWRBTN_STS bit 8 = power
//      button, else a GPE: lid, keyboard or a device), the kernel's IOHibernateState (2 = woke from an image), and a
//      leftover 'AAPL' key in CMOS 0x80 - 0xAB is cleared (after any wake the image it unlocks is invalid).
//    - after the wake: one log line, "wake-reason", "wake-from-hibernation", "wake-pm1", "wake-gpe0", "hibernate-assist";
//      a hibernation wake also takes a full EC snapshot at once (the EC was cold-started).
//    Off with HibernateAssist = 0 or -smc5920g-nohib (then nothing joins the power tree and CMOS is never written).
#define SMC5920G_VERSION "1.2.3"
#define EC_BIAS 10

extern "C" {
void mp_rendezvous_no_intrs(void (*action_func)(void *), void *arg);
int cpu_number(void);
int rdmsr_carefully(uint32_t msr, uint32_t *lo, uint32_t *hi);
uint64_t mach_absolute_time(void);
boolean_t ml_set_interrupts_enabled(boolean_t enable);
void absolutetime_to_nanoseconds(uint64_t abstime, uint64_t *result);
// 1.5.17 (21 Nov 2026, after UVC5920G 1.0.0's panic): no __cxa_atexit stub any more. Built with
// -fno-register-global-dtors-with-atexit -mllvm -disable-atexit-based-global-dtor-lowering the metaclass destructor
// is in __mod_term_func, which the kernel runs if the kext is ever unloaded (a start() that fails, a machine without
// ACSM): the class then leaves OSMetaClass's dictionary instead of pointing into freed memory (system_profiler /
// ioreg panic in OSMetaClass::serializeClassDictionary). Nothing else changed from 1.5.16.
}

#define LOGP "SMC8730G/SMC5920G: "

static inline uint64_t rdmsr64(uint32_t msr) {
	uint32_t lo, hi;
	asm volatile ("rdmsr" : "=a"(lo), "=d"(hi) : "c"(msr));
	return (static_cast<uint64_t>(hi) << 32) | lo;
}

static inline void wrmsr64(uint32_t msr, uint64_t v) {
	asm volatile ("wrmsr" : : "c"(msr), "a"(static_cast<uint32_t>(v)), "d"(static_cast<uint32_t>(v >> 32)));
}

static inline uint64_t rdtsc64() {
	uint32_t lo, hi;
	asm volatile ("rdtsc" : "=a"(lo), "=d"(hi));
	return (static_cast<uint64_t>(hi) << 32) | lo;
}

static inline uint8_t inb8(uint16_t port) {
	uint8_t v;
	asm volatile ("inb %w1, %b0" : "=a"(v) : "Nd"(port));
	return v;
}

static inline uint32_t inl32(uint16_t port) {
	uint32_t v;
	asm volatile ("inl %w1, %0" : "=a"(v) : "Nd"(port));
	return v;
}

static inline void outb8(uint16_t port, uint8_t v) {
	asm volatile ("outb %b0, %w1" : : "a"(v), "Nd"(port));
}

#ifndef kIOACPIMessageDeviceNotification
#define kIOACPIMessageDeviceNotification iokit_family_msg(sub_iokit_acpi, 0x10)
#endif

static inline void cpuid4(uint32_t leaf, uint32_t r[4]) {
	asm volatile ("cpuid" : "=a"(r[0]), "=b"(r[1]), "=c"(r[2]), "=d"(r[3]) : "a"(leaf), "c"(0));
}

static constexpr SMC_KEY K(char a, char b, char c, char d) { return SMC_MAKE_IDENTIFIER(a, b, c, d); }

class SMC5920G;

// A temperature key: value is a pointer to a cached int (degrees C), published as sp78.
class TempValue : public VirtualSMCValue {
	const volatile int32_t *src;
protected:
	SMC_RESULT readAccess() override {
		int32_t t = *src;
		if (t < 0) t = 0;
		if (t > 127) t = 127;
		data[0] = static_cast<SMC_DATA>(t);
		data[1] = 0;
		return SmcSuccess;
	}
public:
	TempValue(const volatile int32_t *s) : src(s) {}
};

// A fan RPM key: fpe2 (unsigned 14.2 fixed point, big endian), value is a pointer to a cached RPM.
class FanValue : public VirtualSMCValue {
	const volatile uint32_t *src;
protected:
	SMC_RESULT readAccess() override {
		uint32_t r = *src;
		if (r > 16383) r = 16383;
		uint16_t v = static_cast<uint16_t>(r << 2);
		data[0] = static_cast<SMC_DATA>(v >> 8);
		data[1] = static_cast<SMC_DATA>(v & 0xFF);
		return SmcSuccess;
	}
public:
	FanValue(const volatile uint32_t *s) : src(s) {}
};

// A voltage key: fp2e (unsigned 2.14 fixed point, big endian), value is a pointer to a cached raw fp2e word.
class VoltValue : public VirtualSMCValue {
	const volatile uint32_t *src;
protected:
	SMC_RESULT readAccess() override {
		uint32_t v = *src;
		data[0] = static_cast<SMC_DATA>((v >> 8) & 0xFF);
		data[1] = static_cast<SMC_DATA>(v & 0xFF);
		return SmcSuccess;
	}
public:
	VoltValue(const volatile uint32_t *s) : src(s) {}
};

// 1.4.0 fan keys with the EC regulator (FanFormat 3): reads come from the cache, writes only store the request;
// the timer applies it (no ACPI from the SMC access path).
class FanKey : public VirtualSMCValue {
public:
	enum Kind : uint32_t { Actual, Min, Max, Target, Force };
	FanKey(SMC5920G *o, Kind k) : owner(o), kind(k) {}
protected:
	SMC5920G *owner;
	Kind kind;
	SMC_RESULT readAccess() override;
	SMC_RESULT update(const SMC_DATA *src) override;
};

class SMC5920G : public IOService {
	OSDeclareDefaultStructors(SMC5920G)
	friend class FanKey;

	static constexpr uint32_t TimerMs = 1000;
	bool lidOn {false};                            // 1.5.12 lid watcher
	int lidPin {-1}, lidSame {0}, lidSent {-1}, powerLogIn {0};
	bool lidWake {false};                          // 1.5.16 lid-open wake test
	uint8_t lwCodes[8] {}, lwN {0}, lwEcSleep {0}, lwEcWake {0};
	uint32_t lwGpe0 {0}, lwGpe1 {0}, lwGpeWake {0}, lwPm1Wake {0};
	bool lwLog {false};
	void lidWakeDrain();
	uint32_t ecBl {0xFFFF};
	bool lidNow {false};                           // first tick after a wake: no 2 s settle time
	void lidTick();
	void logPower(const char *when);
	void bcmTest();
	uint32_t dumpEvery {0};                        // timer ticks between EC RAM snapshots (EcDumpSec)
	uint32_t ecFallbackLast {0};                   // 1.5.20: tick of the last byte-by-byte snapshot
	bool ecFallbackLogged {false};
	uint32_t ecSweep {0x100};                      // 1.5.25: next offset of a running byte-by-byte sweep, 0x100 = none
	uint32_t ecSweepBad {0};
	uint8_t ecSweepBuf[256] {};
	char ecSweepWhy[96] {};
	void ecSweepStep();
	uint8_t ecCache[256] {};                       // 1.5.24: last full snapshot + the live bytes
	bool ecCacheOk {false};
	void ecPublish();
	void ecLive();
	uint32_t fanReg {0xFF}, fanRegHi {0xFF}, fanFormat {0}, fanScale {1}, fanPoll {2};
	static constexpr uint32_t GpuSearchTries = 120;
	static constexpr size_t MaxCpu = 2;

	IOACPIPlatformDevice *acpi {nullptr};
	IOWorkLoop *workloop {nullptr};
	IOTimerEventSource *timer {nullptr};
	IONotifier *vsmcNotifier {nullptr};
	IOMemoryMap *gpuMap {nullptr};
	volatile uint32_t *gpuTherm {nullptr};
	uint32_t gpuTries {0};
	volatile uint32_t gpuRaw {0};
	uint32_t ticks {0};
	// 1.5.42: EC readiness gate (see the header). ecReady: EC methods may run. 1.5.44: polled (ecAttached), no notifier
	volatile bool ecReady {false};
	bool ecSnapDue {true};
	uint64_t ecStartNs {0};
	uint8_t batNudges {0}, batDone {0};            // 1.5.27
	// 1.3.2 performance telemetry
	static constexpr size_t GpuClkRegs = 12;
	IOMemoryMap *gpuClkMap {nullptr};
	volatile uint32_t *gpuMmio {nullptr};          // BAR0 + 0 .. 0x102000: clock / PLL / strap registers
	bool hasAperf {false};
	uint64_t nomKHz {2500000};
	uint64_t lastNs {0};
	uint64_t prevTsc[MaxCpu] {}, prevMperf[MaxCpu] {}, prevAperf[MaxCpu] {};
	bool prevValid {false};
	uint32_t tccSec {0}, prochotSec {0};
	uint32_t busyPm[MaxCpu] {}, effMHz[MaxCpu] {};
	uint32_t tscKHz {0};
	uint32_t gpuClk[3] {};                         // core, shader, memory, kHz
	uint32_t gpuClkRaw[GpuClkRegs] {};
	// 1.3.3 CPU P-state limit sync (see the header)
	IOService *platPlugin {nullptr};
	const OSSymbol *plimitSym {nullptr};
	bool plimitOn {true};
	uint32_t plimitWant {0}, plimitSent {0}, plimitFails {0}, plimitWait {0};
	uint32_t plimitHot {6}, plimitHotC {92}, plimitCoolC {86};
	// 1.5.23 stepping controller (see the header)
	uint32_t plimitNow {0xFF}, plimitCalls {0}, plimitLastSend {0}, plimitLastVal {0xFF}, throttleSec {0},
	         throttleEvents {0};
	uint32_t pstMHz[16] {}, pstN {0};
	uint32_t plimitTop {6}, speedPub {0xFFFFFFFF};                 // 1.5.26
	// 1.5.37: P-state limit ladder level (steps 0, 1, 2, 4, 6, capped at plimitTop) and cool samples toward a step back
	uint32_t plimitLvl {0}, plimitCoolN {0}, plimitRelN {3};
	uint32_t fanLogAt {0}, fanQuiet {0};                            // 1.5.26: fan floor log lines at most every 2 min
	void speedPublish();
	uint32_t plimitRead();
	void plimitPublish(int32_t t);
	// 1.5.18 thermal guard (see the header)
	bool guardOn {true}, hasOdcm {false}, guardFan {false};
	uint32_t guardC {102}, guardFanC {92}, guardStage {0}, guardEvents {0}, guardSecs {0}, guardCool {0};
	// 1.5.19: cool mode switchable at run time (setProperties "cool-mode": 0 off, 70 - 100 = the temperature it starts
	// at; the pane's Cool mode pop-up). base* = the thresholds without cool mode, tj90 = the EC cuts at 90 C (TJ85 = 0).
	uint32_t baseHotC {88}, baseCoolC {82}, baseGuardC {95}, baseGuardFanC {80};
	bool tj90 {false};
	void applyCool(uint32_t cool);
	int32_t guardTemp {0}, guardPeak {0};
	int32_t guardPrevT {0}, guardRise {0};          // 1.5.31: guard sensor, last tick and its rise per second
	int32_t ecHist[3] {};                           // 1.5.34: last 3 EC CTMP reads (median filter)
	uint32_t ecHistN {0}, ecHistWake {0};
	bool ecFace {false};                            // 1.5.34: CTMP counted at face value (3 C hysteresis)
	uint32_t plimitLogAt {0}, plimitLogVal {0};     // 1.5.31: P-state limit log
	// 1.5.37: rise = median of the last 3 per-second rises, used only from guardRiseC up; modulation steps back one
	// stage after guardRelN samples in a row under the stage's threshold - guardRelC
	int32_t riseHist[3] {};
	uint32_t riseN {0}, guardRiseC {88}, guardRelC {6}, guardRelN {3}, guardCoolN {0};
	// 1.5.38: EC backstop line, seconds between steps up, tick of the last stage / ladder change, stage log budget
	uint32_t guardEcC {97}, guardStepS {5}, guardChgAt {0}, plimitChgAt {0}, guardLogWin {0}, guardLogN {0}, guardLogSkip {0};
	// 1.5.43 quiet logs: kind 0 modulation, 1 fan floor, 2 speed limit, 3 platform plugin
	uint32_t qlSeen {0}, qlN[4] {}, qlWin[4] {};
	char qlNow[4][32] {};
	int32_t ecLast {0};                             // 1.5.38: last good EC CTMP median (a bad read keeps it)
	int32_t ecPrev {0}, ecRiseHist[3] {};           // 1.5.38 review: EC rise per second (median of 3) for the backstop
	uint32_t ecRiseN {0}, coreBadN {0};
	int32_t guardEcLine() const { return tj90 && guardEcC > 86 ? 86 : static_cast<int32_t>(guardEcC); }
	volatile uint32_t odcmWant {0}, odcmMask {0};
	// 1.5.46: the guard's duty level (0 off, 4 = 50 %, 5 = 25 %) and its last change, and the guard's fan floor write,
	// done after the clock steps of the tick; 1.5.48: guardLvlOn, the level in force (written by this tick's rendezvous)
	uint32_t guardLvlOn {0}, guardLvl {0}, guardLvlAt {0}, guardLvlPl {0};
	bool guardFanDue {false}, guardEcHeld {false};  // guardEcHeld: the EC backstop asked; its release line holds
	uint32_t ecSlowN {0}, ecSlowPub {0};            // 1.5.48: ACPI EC calls over 500 ms since boot (ec-slow-calls)
	// 1.5.47: SSDT-SENS ACSM.FANW / FANM (0 not tried, 1 there, 2 missing), the tick a fan write part took over 1 s,
	// the level to read back on the next tick (fanVerifyAt: the tick it was sent), skipped writes, read-back mismatches
	bool pm2FanOn {false};                         // 1.5.51
	uint32_t fanStallN {0};                        // 1.5.52
	uint32_t hbAt {0};                             // 1.5.53 heartbeat: tick of the last line
	int32_t hbAc {-1};                             // 1.5.53: last AC state seen (-1 unknown)
	bool fanTraceOn {false};                       // 1.5.53
	uint32_t pm2FanN {0}, pm2FanMiss {0}, pm2FanFall {0};
	uint32_t fanHaveW {0}, fanHaveM {0}, fanSlowTick {0}, fanVerifyL {0}, fanVerifyAt {0}, fanSkipN {0}, fanBadN {0};
	// 1.5.47: EC calls per second, the last 10 s (awake seconds since boot, calls, us), and its log lines this boot
	uint32_t ecRingT[10] {}, ecRingN[10] {}, ecRingUs[10] {}, ecRingI {0}, ecRingLogN {0};
	char ecRingTxt[200] {};
	// 1.5.40: interrupts-off windows, ACPI EC call time and GPU guard sends (us): this tick, boot maxima, buckets
	volatile uint32_t latIrqTick {0}, latEcTick {0}, latEcSum {0}, latEcN {0};
	volatile uint32_t latIrqBoot {0}, latTrcBoot {0}, latEcBoot {0}, latGpuBoot {0}, latGpuRootBoot {0};
	volatile uint64_t latCpuIn[MaxCpu] {}, latCpuOut[MaxCpu] {};   // readCoreTemp entry / exit clock per core
	uint32_t latIrqPub {0xFFFFFFFF}, latTrcPub {0xFFFFFFFF}, latEcPub {0xFFFFFFFF}, latSumBoot {0}, latSumPub {0xFFFFFFFF};
	uint32_t latIrqB[4] {}, latEcB[4] {}, latBPub[6] {}, latTicks {0}, latGpuAt {0}, latGpuMin {0};
	char latTxt[224] {};
	static uint64_t latNow() {
		uint64_t ns = 0;
		absolutetime_to_nanoseconds(mach_absolute_time(), &ns);
		return ns;
	}
	static void latMax(volatile uint32_t &m, uint32_t us) {
		uint32_t o;
		while ((o = m) < us && !__sync_bool_compare_and_swap(&m, o, us)) {}
	}
	static uint32_t latUs(uint64_t t0) {
		uint64_t n = latNow();                     // the thread can change core between the reads: skewed TSCs
		uint64_t d = n > t0 ? (n - t0) / 1000 : 0; // must not wrap to 4294967295
		return d > 0xFFFFFFFFULL ? 0xFFFFFFFFU : static_cast<uint32_t>(d);
	}
	// a0 / a1: mach_absolute_time() read inside the interrupts-off window; converted here, after it
	static uint32_t latSpan(uint64_t a0, uint64_t a1) {
		uint64_t n0 = 0, n1 = 0;
		absolutetime_to_nanoseconds(a0, &n0);
		absolutetime_to_nanoseconds(a1, &n1);
		uint64_t d = n1 > n0 ? (n1 - n0) / 1000 : 0;
		return d > 0xFFFFFFFFULL ? 0xFFFFFFFFU : static_cast<uint32_t>(d);
	}
	void latIrq(uint64_t a0, uint64_t a1) { uint32_t us = latSpan(a0, a1); latMax(latIrqTick, us); latMax(latIrqBoot, us); }
	// 1.5.41: the call that set the boot maximum (ACPI method, its argument or ~0, awake seconds since boot when it started)
	const char *volatile latEcWhat {nullptr};
	volatile uint32_t latEcArg {0}, latEcAt {0};
	void latEc(uint64_t t0, const char *what, uint32_t arg = 0xFFFFFFFFU) {
		uint32_t us = latUs(t0);
		if (us > latEcBoot) {                      // a racing caller can only mix two real calls' fields
			latEcWhat = what;
			latEcArg = arg;
			latEcAt = static_cast<uint32_t>(t0 / 1000000000ULL);
		}
		__sync_fetch_and_add(&latEcN, 1U);
		uint32_t o;                                // saturating add: the tick sum never wraps
		do { o = latEcSum; } while (!__sync_bool_compare_and_swap(&latEcSum, o, o > 0xFFFFFFFFU - us ? 0xFFFFFFFFU : o + us));
		if (us > 500000)
			__sync_fetch_and_add(&ecSlowN, 1U);   // 1.5.48: ec-slow-calls
		latMax(latEcTick, us);
		latMax(latEcBoot, us);
	}
	void latPublish();
	volatile uint32_t odcmSeen[MaxCpu] {};
	uint32_t odcmPub {0xFFFFFFFF};
	void thermalGuard();
	bool quietFirst(uint32_t k, const char *now, bool force = false);
	void quietFlush();
	// 1.4.0 fan regulator (FanFormat 3, see the header)
	static constexpr size_t FanLevels = 5;
	bool fanEc {false}, fanCtl {false};
	uint32_t fanFloorMin {1000};
	uint32_t fanAuto {0xFF}, fanHeld {0xFF}, fanMode {0}, fanEc60 {0};
	uint32_t fanPeriod {0}, fanZero {0}, fanFails {0};
	uint32_t fanTraceN {0}, fanSentL {0}, fanSentOver {0xFF}, fanSentAt {0};   // 1.5.44 fan trace
	// 1.5.44 guard: no rise forecast up to this tick; the fan floor's last tick of need
	uint32_t riseBlankTo {0}, guardFanNeedAt {0};
	bool fanForced {false};
	uint32_t fanHandBack {0}, fanWrites {0};
	uint32_t fanFloorLvl {0}, fanFloorRpm {0};
	// 1.5.44b: the floor in force as published (level, since tick), its text; the last poll's RPM over FanMax
	uint32_t fanFloorPubL {0xFF}, fanFloorSince {0}, fanOverPrev {0};
	char fanFloorTxt[96] {};
	// 1.5.35 idle fan curve (see the header)
	uint32_t idleFanC {58}, idleSince {0};
	bool idleOn {false}, idleWas {false};
	bool idleFanWant(uint32_t home);
#ifndef SMC5920G_LEO
	// 1.5.36 GPU clock guard (see the header)
	static constexpr uint32_t GpuAggr = 0xE0014001;
	bool gpuGuardOn {true}, gpuAgpm {false}, gpuWs {false}, gpuFresh {true};
	uint8_t gpuGate {0};                            // 0 not checked yet, 1 machine / OS / card pass, 2 they do not
	IOService *gpuPci {nullptr};
	uint32_t gpuBand {0}, gpuSlowTicks {0}, gpuAsserts {0}, gpuAssertAt {0}, gpuLogAt {0};
	uint32_t gpuMinAt {0}, gpuMinN {0}, gpuAgpmAt {0};
	bool gpuLogged {false};
	uint32_t gpuPubBusy {0xFFFFFFFF}, gpuPubTarget {0xFFFFFFFF}, gpuPubAsserts {0xFFFFFFFF};
	char gpuGuardTxt[96] {};
	void gpuGuard();
	bool gpuGuardGate();
	void gpuGuardSay(const char *txt);
	int32_t gpuBusyPct();
	uint32_t gpuFbAggr(uint32_t state, bool send);
	thread_call_t gpuFbCall {nullptr};              // sends gpuFbState to the framebuffers outside the gate
	volatile uint32_t gpuFbState {0};
#endif
	uint32_t fanPub[8] {0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF};
	// 1.4.0 MSR snapshot / IDA
	static constexpr size_t SnapMsrs = 10;
	static constexpr uint32_t SnapMsr[SnapMsrs] = {0x17, 0xCD, 0xCE, 0x198, 0x199, 0x19D, 0x1A0, 0xE2, 0xEE, 0xE7};
	uint64_t msrSnap[MaxCpu][SnapMsrs] {};
	uint32_t msrOk[MaxCpu] {};
	bool idaEngage {true};
	uint32_t idaCleared {0};
	uint32_t hfmRatio2 {25};                       // highest normal ratio x2 (12.5x), from IA32_PLATFORM_ID
	uint32_t idaSec[MaxCpu] {}, mhzMax[MaxCpu] {};
	// 1.5.0 sleep / wake (see the header)
	enum : uint8_t { CrBase = 0xF0, CrMagic = 0xF0, CrSleeps, CrStage, CrPhase, CrLogin, CrPci0, CrPci1, CrPci2, CrPci3,
		CrTsc, CrWakes, CrSata, CrStall, CrAlive, CrGpu, CrEnd };
	static constexpr uint8_t CrumbMagic = 0xA5;
	static constexpr uint32_t ActionPriority = 0x10000;
	IONotifier *pmNotifier {nullptr};
	volatile bool asleep {false};
	volatile bool radioDirty {false};
	volatile bool resumeFallback {false};
	bool woke {false};
	uint32_t wakeAge {0};
	uint32_t sleeps {0}, wakes {0};
	bool traceOn {true}, traceReg {false};
	volatile uint32_t pm2Lock {0};
	uint32_t pm2Fails {0};
	bool pm2Dead {false};
	bool verifyPending {false};
	bool lateDone {false}, traceArmed {false};
	static constexpr uint32_t LateTicks = 20;
	uint8_t crumbVal[CrEnd - CrBase] {};
	uint32_t crumbKnown {0};
	uint8_t lastRec[CrEnd - CrBase] {};
	bool lastValid {false}, lastNamed {false};
	volatile uint32_t tracePhase {0}, tracePci {0};
	char pciName[32][8] {};
	uint32_t pciCount {0};
	IOWorkLoop *wdLoop {nullptr};
	uint32_t wdSec {0};
	volatile bool wdArmed {false};
	volatile uint32_t tscArrive {0}, tscNeed {0}, tscCpus {0};
	volatile uint64_t tscSample[MaxCpu] {};
	IOMemoryMap *hpetMap {nullptr};
	volatile uint32_t *hpet {nullptr};
	uint64_t hpetFs {0};
	uint64_t prevHpet {0}, prevHpetTsc {0};
	uint32_t tscHpetKHz {0};
	// 1.5.9: is AppleIntelCPUPowerManagement using deep C-states? Penryn's LAPIC timer stops in C3/C4, so AICPM arms an
	// HPET comparator before every deep idle: count the samples in which timer 0-2's comparator moved.
	uint32_t hpetCmpPrev[3] {}, hpetCmpMoves[3] {}, hpetSamples {0};
	uint32_t idaWakeFix {0};
	uint32_t radioCycles[2] {};
	// 1.5.2 wake monitor
	IOMemoryMap *sataMap {nullptr};
	volatile uint32_t *abar {nullptr};
	uint32_t sataTries {0};
	IOTimerEventSource *monTimer {nullptr};
	volatile bool monRun {false};
	volatile uint32_t monAge {0};
	volatile uint8_t curStage {0};
	uint32_t stallSec {0}, stallMax {0}, lastPend {0};
	uint32_t gpuBoot0 {0};
	// 1.5.3
	uint32_t fanMenuLvl {0}, fanMenuPub {0xFFFFFFFF}, fanTablePub {0xFFFFFFFF};
	uint32_t tempPub[3] {0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF};
	// 1.5.39: publish-on-change cache (pubNum, index-based: no pointer tables), saved copies of two register blocks,
	// and this tick's EC 0x51 / 0x58 / 0x59 / 0x60 for ecLive (tickEcAt = ticks + 1 when read, 0 = not valid)
	uint64_t pubCache[24] {};
	uint32_t pubValid {0};                          // bit i: pubCache[i]; bit 24: thermPub, bit 25: clkPub
	uint32_t thermPub[MaxCpu] {};
	uint32_t clkPub[GpuClkRegs] {};
	uint8_t tickEcV[4] {};
	uint32_t tickEcAt[4] {};
	void pubNum(uint32_t i, const char *key, uint64_t v, uint32_t bits);
	void tickEc(uint32_t i, uint32_t v) { tickEcV[i] = static_cast<uint8_t>(v); tickEcAt[i] = ticks + 1; }
	IOMemoryMap *sataCfgMap {nullptr};
	volatile uint8_t *sataCfg {nullptr};
	uint16_t pcsBoot {0}, mapBoot {0};
	IOMemoryMap *pataCfgMap {nullptr};             // 1.5.54
	volatile uint8_t *pataCfg {nullptr};
	uint8_t pataSleep[24] {}, pataWake[24] {};
	bool pataHave {false}, pataOn {false};
	volatile uint32_t pataDiff {0}, pataRestored {0}, pataWakeN {0};
	volatile uint32_t pataOut {0}, pataOutWake {0};   // 1.5.55: 0 none, 1 same, 2 not answering, 3 differ/off, 4 restored
	volatile uint16_t pcsWake {0}, mapWake {0};
	volatile uint32_t pcsRestored {0}, pcsWakeSeen {0};
	uint32_t isStuckSec {0}, phyDownSec {0}, lastIs {0};
	// 1.5.4 WLAN indicator LED (the card's LED_WLAN# pin, driven from the card's chipcommon GPIO)
	IOMemoryMap *wlanMap {nullptr}, *wlanCfgMap {nullptr};
	volatile uint8_t *wlanBar {nullptr}, *wlanCfg {nullptr};
	uint32_t wlanTries {0};
	uint16_t wlanDev {0};
	uint8_t wlanPm {0};
	int8_t ledPin {-1};                                // GPIO being driven (-1: none yet)
	bool ledActiveLow {false};
	int8_t ledState {-1};
	uint32_t ledWrites {0};
	volatile uint8_t ledMode {0};                      // 0 follows the WLAN radio, 1 always on, 2 always off
	// 1.5.5: auto pin (SPROM, else b43's defaults), a manual override from the pane / menu bar, and the original
	// control / output / enable bits of every pin driven, put back when another pin is chosen
	bool ledOff {false};                               // WlanLed = 0 / -smc5920g-noled
	int8_t ledAutoPin {-1};
	bool ledAutoLow {false};
	bool ledAutoB43 {false};
	volatile uint8_t ledUser {0xFF};                   // 0xFF auto, else GPIO 0-3 | 0x80 active low
	uint8_t ledCfgPin {0xFF};                          // 1.5.6: personality WlanLedPin = what "automatic" means here
	uint8_t ledTouched {0};
	uint32_t ledOrigCtl {0}, ledOrigOut {0}, ledOrigEn {0};
	char ledStatus[120] {};
	// 1.5.6
	char ledCard[96] {};
	char hwRadioStatus[96] {};
	IOACPIPlatformDevice *ecDev {nullptr};
	bool ecDevLooked {false};
	uint32_t gateRearms {0}, gateLastTick {0}, gateFails {0};
	int32_t gateByte {-1};
	// 1.5.7
	bool btFix {true};
	bool btBeforeSleep {false};
	uint32_t btCycles {0};
	bool btHciPresent();
	void btWakeCheck(uint32_t attempt);
	// 1.5.8
	bool btAlways {false};                          // 1.5.34: BtWakeCycle = 2 only
	bool btRadioBeforeSleep {false};
	bool btSeen {false};
	uint8_t btOffTicks {0};
	uint32_t btWakeCycles {0}, btMissTicks {0}, btEpisode {0};
	bool btWakeDone {false};
	bool btUsbPresent();
	void btDescribe(char *buf, size_t n, bool usb, bool hci);
	void btCycleStart(const char *why);
	void btTick();
	uint8_t hwOffReads {0}, hwOffTicks {0};
	int8_t hwState {-1};
	uint32_t hwFixTick {0}, hwFixes {0};
	// 1.5.24
	uint32_t radioSwitchFails {0};
	// 1.5.58: radios through WMI (personality key WmiRadio = 1, the 8730G only). See wmiFind().
	bool wmiOn {false}, wmiLooked {false};
	uint32_t wmiAt {0}, wmiTry {0}, wmiFirst {0}, wmiDevs {0}, wmiSoon {0}, wmiWant {0};                // SMC8730G: tick of the last read, retries of an unanswered radio
	IONotifier *wmiNote {nullptr};
	uint32_t wmiHas {0};                           // bit 0 WLAN, bit 1 Bluetooth: the firmware answered 0 or 1
	IOACPIPlatformDevice *wmiDev {nullptr};
	char wmiMethod[8] {};
	void wmiFind();
	bool wmiCall(uint32_t id, uint32_t in, uint32_t &out);
	bool wmiState(uint32_t dev, uint32_t &on);
	bool wmiSet(uint32_t dev, bool on);
	char radioLast[128] {};
	IOACPIPlatformDevice *ecDevice();
	uint32_t ecAttached();
	bool forceRadio(uint32_t dev, bool on, uint32_t &status);
	int32_t radioFirmware(uint32_t dev);

	VirtualSMCAPI::Plugin vsmcPlugin {
		"SMC5920G",
		parseModuleVersion(SMC5920G_VERSION),
		VirtualSMCAPI::Version,
	};

public:
	volatile int32_t tjmax {105};
	volatile int32_t coreTemp[MaxCpu] {};
	volatile int32_t cpuDie {0};
	volatile int32_t cpuProx {0};
	volatile int32_t gpuTemp {0};
	volatile uint32_t coreRaw[MaxCpu] {};
	volatile uint32_t perfRaw[MaxCpu] {};
	volatile uint64_t tscNow[MaxCpu] {}, mperfNow[MaxCpu] {}, aperfNow[MaxCpu] {};
	int32_t radioBits {-1};
	volatile uint32_t fanRpm {0};
	volatile uint32_t fanMinV {0}, fanMaxV {0};
	volatile uint32_t fanReqMin {0}, fanReqTgt {0}, fanForce {0};   // SMC key writes (F0Mn, F0Tg, FS!)
	volatile uint32_t fanTgtV {0};
	volatile uint64_t ctlRaw[MaxCpu] {};
	uint32_t fanRawLast {0xFFFFFFFF};
	volatile uint32_t vcoreFp2e {0};
	volatile int32_t mchTemp {0};
	volatile int32_t ecGpuTemp {0};
	int32_t mchCalAdd {0}, mchCalMul {0};

	bool start(IOService *provider) override;
	IOReturn setProperties(OSObject *properties) override;
	void stop(IOService *provider) override;
	IOReturn message(UInt32 type, IOService *provider, void *argument) override;
	using IOService::callPlatformFunction;
	IOReturn callPlatformFunction(const OSSymbol *functionName, bool waitForFunction,
		void *param1, void *param2, void *param3, void *param4) override;

private:
	static void readCoreTemp(void *arg);
	static void odcmSet(SMC5920G *that, int cpu);  // 1.5.46: MSR 0x19A on this core (rendezvous, interrupts off)
	static void readMsrSnap(void *arg);
	static bool vsmcNotificationHandler(void *sensors, void *refCon, IOService *vsmc, IONotifier *notifier);
	void timerFired();
	void ecSnapshot();
	void findGpu();
	void perfSample();
	void gpuClocks();
	void plimitSync();
	uint32_t gr(uint32_t off) const { return gpuMmio[off >> 2]; }
	uint32_t gpuCrystal() const;
	uint32_t gpuPllRef(uint32_t sel) const;
	uint32_t gpuReadPll(uint32_t base, uint32_t sel) const;
	uint32_t gpuDom6() const;
	void addTemp(SMC_KEY key, const volatile int32_t *src);
	void sortKeys();
	void pollRadios();
	void wmiAnswers(uint32_t devs);
	void pollFan();
	bool ecByte(uint32_t off, uint32_t &val);
	uint32_t cfg(const char *key, uint32_t def);
	void addFanKeys();
	void pollFanEc();
	void fanControl();
	void fanFloorUpdate();
	void fanTrace(uint32_t rpm);
	void heartbeat();                              // 1.5.53
	bool fanCall(const char *method, uint32_t arg, bool withArg, uint32_t &ret);
	bool fanWrite(uint32_t lv, uint32_t &ret, bool inTick);   // 1.5.47
	bool fanWriteL(uint32_t lv, uint32_t &ret);    // review of 1.5.48
	void fanVerify();
	void ecRingPush(uint32_t n, uint32_t us);
	uint32_t fanWinRpm(uint32_t level, bool fast) const;
	uint32_t fanLevelFor(uint32_t rpm) const;
	void fanPublish(size_t i, const char *key, uint32_t v);
	void msrSnapshot();
	void pollMch();
	static int32_t cfgSigned(OSObject *o, int32_t def);
	bool setRadio(uint32_t dev, bool on);
	bool cycleRadio(uint32_t dev);
	// 1.5.0
	static IOReturn pmHandler(void *target, void *refCon, UInt32 messageType, IOService *provider,
		void *messageArgument, vm_size_t argSize);
	static void traceHandler(void *target, uint32_t pciBusy, uint32_t word);
	static void tscProbe(void *arg);
	static void tscCount(void *arg);
	static void idaFix(void *arg);
	bool pm2Wait();
	void crumb(uint8_t off, uint8_t val);
	bool pm2Fan(uint32_t lv, uint32_t &ret, uint32_t &us);   // 1.5.51
	void readLastRecord();
	void publishLastRecord();
	bool loadPciNames();
	void pciNames(uint32_t mask, char *out, size_t len) const;
	void willSleep();
	void willPowerOn();
	void hasPoweredOn();
	void afterWake();
	// 1.5.56: hibernation assist (see the header)
	IOReturn setPowerState(unsigned long state, IOService *dev) override;
	bool hibOn {false}, hibPM {false}, hibWokeS4 {false};
	const volatile uint32_t *hibStatePtr {nullptr};   // the kernel's gIOHibernateState (root domain IOHibernateState)
	uint8_t hibKey[44] {};
	volatile uint32_t hibKeyLen {0}, hibKeyRes {0}, hibKeyLeft {0};
	uint32_t hibSleeps {0}, hibImgAt {0}, wakePm1 {0}, wakeGpe {0};
	void hibStart();
	void hibAtSleep();
	void hibSleepAction();
	void hibWakeAction();
	void hibAfterWake();
	int64_t measureTscSkew();
	void setupHpet();
	void hpetSample();
	void lateInit();
	void batteryNudge();                           // 1.5.27
	// 1.5.2
	void setStage(uint8_t st);
	void findSata();
	uint8_t sataState();
	void sataLog(const char *tag);
	uint8_t gpuState() const;
	void monFired();
	void wakePanic(const char *why);
	// 1.5.3
	void setupSataCfg();
	void sataPcsWake();
	void publishPcs();
	void setupPataCfg();                           // 1.5.54
	void pataWakeAction();
	void pataLog(const char *when);
	void publishFanMenu();
	// 1.5.4
	void findWlan();
	bool wlanUp(char *why, size_t n) const;
	void wlanLed();
	bool rootPortBroadcom(const char *rp, uint32_t &bus);
	void wlanHwRadio();
	bool radioGates();                             // 1.5.39: true when EC 0x60 was read this tick
	void ledProbe();
	void ledRestore(int pin);
	void ledPublish(const char *s);
};

OSDefineMetaClassAndStructors(SMC5920G, IOService)

void SMC5920G::readCoreTemp(void *arg) {
	auto that = static_cast<SMC5920G *>(arg);
	int cpu = cpu_number();
	if (cpu < 0 || cpu >= static_cast<int>(MaxCpu))
		return;
	that->latCpuIn[cpu] = mach_absolute_time();   // 1.5.40
	that->perfRaw[cpu] = static_cast<uint32_t>(rdmsr64(0x198));   // IA32_PERF_STATUS
	that->ctlRaw[cpu] = rdmsr64(0x199);           // IA32_PERF_CTL (bit 32: IDA disengage)
	if (that->hasAperf) {                         // CPUID.06H:ECX[0], checked once in start()
		that->tscNow[cpu] = rdtsc64();
		that->mperfNow[cpu] = rdmsr64(0xE7);      // IA32_MPERF: nominal-rate ticks in C0
		that->aperfNow[cpu] = rdmsr64(0xE8);      // IA32_APERF: actual-clock ticks in C0
	}
	uint64_t st = rdmsr64(0x19C);                 // IA32_THERM_STATUS
	that->coreRaw[cpu] = static_cast<uint32_t>(st);
	if (st & 0x80000000ULL)                        // reading valid
		that->coreTemp[cpu] = that->tjmax - static_cast<int32_t>((st >> 16) & 0x7F);
	if (that->hasOdcm)                             // 1.5.18 thermal guard: on-demand clock modulation, bits 4:1 only
		odcmSet(that, cpu);
	that->latCpuOut[cpu] = mach_absolute_time();  // 1.5.40
}

// 1.5.18: the guard's duty (odcmWant) on this core, in the per-tick rendezvous (readCoreTemp): the duty the guard
// decided in the last tick, read back at once (odcmSeen, guard-odcm)
void SMC5920G::odcmSet(SMC5920G *that, int cpu) {
	uint64_t cm = rdmsr64(0x19A);
	uint32_t cur = static_cast<uint32_t>(cm) & 0x1E, want = that->odcmWant & 0x1E;
	uint32_t bit = 1U << cpu;
	if (want) {
		if (cur != want) {
			wrmsr64(0x19A, (cm & ~0x1EULL) | want);
			__sync_fetch_and_or(&that->odcmMask, bit);
		}
	} else if (that->odcmMask & bit) {             // release only what this kext engaged
		if (cur)
			wrmsr64(0x19A, cm & ~0x1EULL);
		__sync_fetch_and_and(&that->odcmMask, ~bit);
	}
	that->odcmSeen[cpu] = static_cast<uint32_t>(rdmsr64(0x19A)) & 0x1F;
}

// 1.4.0: one-time MSR snapshot on each core (rendezvous, interrupts off). rdmsr_carefully returns non-zero instead of
// faulting when an MSR does not exist, so the list cannot panic on another CPU model.
void SMC5920G::readMsrSnap(void *arg) {
	auto that = static_cast<SMC5920G *>(arg);
	int cpu = cpu_number();
	if (cpu < 0 || cpu >= static_cast<int>(MaxCpu))
		return;
	for (size_t i = 0; i < SnapMsrs; i++) {
		uint32_t lo = 0, hi = 0;
		if (rdmsr_carefully(SnapMsr[i], &lo, &hi) == 0) {
			that->msrSnap[cpu][i] = (static_cast<uint64_t>(hi) << 32) | lo;
			that->msrOk[cpu] |= 1U << i;
		}
	}
	// IA32_PERF_CTL bit 32 = IDA disengage (per core, kept by read-modify-write P-state changes). Clear it when IDA is
	// enabled in IA32_MISC_ENABLE (bit 38 clear) so a P0 request can reach the IDA ratio. Interrupts are off on every
	// CPU here, so nothing else writes IA32_PERF_CTL between our read and write.
	const uint32_t ctlBit = 1U << 4, miscBit = 1U << 6;
	if (that->idaEngage && (that->msrOk[cpu] & ctlBit) && (that->msrOk[cpu] & miscBit) &&
		(that->msrSnap[cpu][4] & (1ULL << 32)) && !(that->msrSnap[cpu][6] & (1ULL << 38))) {
		wrmsr64(0x199, rdmsr64(0x199) & ~(1ULL << 32));
		that->idaCleared |= 1U << cpu;
	}
}

void SMC5920G::msrSnapshot() {
	mp_rendezvous_no_intrs(readMsrSnap, this);
	setProperty("msr-boot", msrSnap, sizeof(msrSnap));
	setProperty("msr-boot-ok", msrOk, sizeof(msrOk));
	static const char names[SnapMsrs][24] = {"msr-17-platform-id", "msr-cd-fsb-freq", "msr-ce-fsb-clock-vcc",
		"msr-198-perf-status", "msr-199-perf-ctl", "msr-19d-therm2-ctl", "msr-1a0-misc-enable", "msr-e2-pkg-cst-config",
		"msr-ee-ext-config", "msr-e7-mperf"};
	for (size_t i = 0; i < SnapMsrs; i++)
		if (msrOk[0] & (1U << i))
			setProperty(names[i], static_cast<unsigned long long>(msrSnap[0][i]), 64);
	// Highest normal (non-IDA) ratio: IA32_PLATFORM_ID[12:8] + [14] half step, as coreboot's speedstep code reads it.
	if (msrOk[0] & 1U) {
		uint32_t pid = static_cast<uint32_t>(msrSnap[0][0]);
		uint32_t r2 = ((pid >> 8) & 0x1F) * 2 + ((pid >> 14) & 1);
		if (r2 >= 12 && r2 <= 40)
			hfmRatio2 = r2;
	}
	setProperty("platform-id-max-ratio-x10", static_cast<unsigned long long>(hfmRatio2 * 5), 32);
	setProperty("ida-disengage-cleared", static_cast<unsigned long long>(idaCleared), 32);
	if (idaCleared)
		IOLog(LOGP "IA32_PERF_CTL IDA disengage bit was set (cores mask 0x%x), cleared\n", idaCleared);
	IOLog(LOGP "MSR 0xCE 0x%llx, PLATFORM_ID 0x%llx, PERF_STATUS 0x%llx, MISC_ENABLE 0x%llx\n",
		  static_cast<unsigned long long>(msrSnap[0][2]), static_cast<unsigned long long>(msrSnap[0][0]),
		  static_cast<unsigned long long>(msrSnap[0][3]), static_cast<unsigned long long>(msrSnap[0][6]));
}

void SMC5920G::findGpu() {
	if (gpuTherm || gpuTries >= GpuSearchTries)
		return;
	gpuTries++;
	OSDictionary *match = serviceMatching("IOPCIDevice");
	if (!match)
		return;
	OSIterator *it = getMatchingServices(match);
	match->release();
	if (!it)
		return;
	while (OSObject *obj = it->getNextObject()) {
		// Only IOService / IORegistryEntry calls here, so the kext does not depend on the IOPCIFamily
		// version (2.6.1 rollback or 2.6.5 stock on 10.6.8, 2.7 on Lion).
		IOService *pci = OSDynamicCast(IOService, obj);
		if (!pci)
			continue;
		OSData *ven = OSDynamicCast(OSData, pci->getProperty("vendor-id"));
		OSData *cls = OSDynamicCast(OSData, pci->getProperty("class-code"));
		if (!ven || !cls || ven->getLength() < 2 || cls->getLength() < 4)
			continue;
		uint16_t vid = *static_cast<const uint16_t *>(ven->getBytesNoCopy());
		uint32_t cc = *static_cast<const uint32_t *>(cls->getBytesNoCopy());
		if (vid != 0x10DE || (cc >> 16) != 0x03)
			continue;
		IODeviceMemory *bar = nullptr;
		for (UInt32 i = 0; i < pci->getDeviceMemoryCount(); i++) {
			IODeviceMemory *m = pci->getDeviceMemoryWithIndex(i);
			// IOPCIBridge tags each range with the assigned-addresses phys.hi word: low byte = config register
			if (m && (m->getTag() & 0xFF) == 0x10) {
				bar = m;
				break;
			}
		}
		if (!bar || bar->getLength() < 0x21000)
			continue;
		IODeviceMemory *sub = IODeviceMemory::withSubRange(bar, 0x20000, 0x1000);
		if (!sub)
			continue;
		IOMemoryMap *map = sub->map();
		sub->release();
		if (!map)
			continue;
		gpuMap = map;
		gpuTherm = reinterpret_cast<volatile uint32_t *>(map->getVirtualAddress() + 0x400);
		// 1.3.2: clock registers (read only). Separate map; temperature reading does not depend on it.
		if (bar->getLength() >= 0x102000) {
			IODeviceMemory *clk = IODeviceMemory::withSubRange(bar, 0, 0x102000);
			if (clk) {
				gpuClkMap = clk->map();
				clk->release();
				if (gpuClkMap) {
					gpuMmio = reinterpret_cast<volatile uint32_t *>(gpuClkMap->getVirtualAddress());
					gpuBoot0 = gpuMmio[0];          // PMC_BOOT_0, for the wake monitor's GPU check
				}
			}
		}
		setProperty("gpu-bar0", static_cast<unsigned long long>(bar->getPhysicalAddress()), 64);
		IOLog(LOGP "GPU sensor at BAR0 0x%llx + 0x20400\n", static_cast<unsigned long long>(bar->getPhysicalAddress()));
		break;
	}
	it->release();
}

// 1.5.4: WLAN indicator LED. The 5920G's orange WLAN light hangs off the mini-PCIe LED_WLAN# pin, which the card drives
// from a chipcommon GPIO named in its SPROM (gpio0-3 "ledbh" bytes: behaviour in bits 6:0, bit 7 = active low).
// Apple's Broadcom drivers carry no LED code (no wlc_led in AirPortBrcm4311 / 43224), so the light stayed dark.
// Broadcom PCIe chips map their chipcommon core at BAR0 + 12 KB and the SPROM shadow at BAR0 + 4 KB, beside the
// driver's sliding 4 KB window, so nothing here moves the window. Only the one GPIO bit is touched (read-modify-write,
// interrupts off on this CPU): output enable on, output = radio state (EC WLST). Checks before every access: the
// card's config space (MCFG) shows the same vendor / device, memory decode on, PCI power state D0, chipcommon chip id
// 0x4311 / 0x4312. The light follows the radio switch (button, menu, pane), like Windows' "radio" LED.
// 1.5.6: is there a Broadcom 802.11 card behind root port <rp> (acpi-path ".../<rp>@...")? Read straight from MCFG
// (bridge secondary bus 0x19, then the card's vendor / device), so the answer does not depend on IOKit having
// registered the card yet. bus = the card's bus number (0 if none).
bool SMC5920G::rootPortBroadcom(const char *rp, uint32_t &bus) {
	bus = 0;
	OSDictionary *match = serviceMatching("IOPCIDevice");
	if (!match)
		return false;
	OSIterator *it = getMatchingServices(match);
	match->release();
	if (!it)
		return false;
	bool found = false;
	size_t rl = strlen(rp);
	while (OSObject *obj = it->getNextObject()) {
		IOService *pci = OSDynamicCast(IOService, obj);
		OSString *ap = pci ? OSDynamicCast(OSString, pci->getProperty("acpi-path")) : nullptr;
		OSData *reg = pci ? OSDynamicCast(OSData, pci->getProperty("reg")) : nullptr;
		if (!ap || !reg || reg->getLength() < 4)
			continue;
		const char *a = ap->getCStringNoCopy();
		const char *hit = nullptr;
		for (const char *q = a; *q && !hit; q++)
			if (q[0] == '/' && strncmp(q + 1, rp, rl) == 0 && q[1 + rl] == '@' && !strchr(q + 1, '/'))
				hit = q;
		if (!hit)
			continue;                                  // not the root port itself (its children have a longer path)
		uint32_t hi = *static_cast<const uint32_t *>(reg->getBytesNoCopy());
		uint32_t b = (hi >> 16) & 0xFF, dv = (hi >> 11) & 0x1F, fn = (hi >> 8) & 7;
		IODeviceMemory *cm = IODeviceMemory::withRange(0xE0000000ULL + (b << 20) + (dv << 15) + (fn << 12), 0x40);
		IOMemoryMap *map = cm ? cm->map(kIOMapInhibitCache) : nullptr;
		if (cm)
			cm->release();
		if (!map)
			break;
		volatile uint8_t *c = reinterpret_cast<volatile uint8_t *>(map->getVirtualAddress());
		uint32_t sec = c[0x19];
		map->release();
		if (sec == 0 || sec == 0xFF)
			break;
		IODeviceMemory *dm = IODeviceMemory::withRange(0xE0000000ULL + (static_cast<uint64_t>(sec) << 20), 0x10);
		IOMemoryMap *dmap = dm ? dm->map(kIOMapInhibitCache) : nullptr;
		if (dm)
			dm->release();
		if (!dmap)
			break;
		uint32_t id = *reinterpret_cast<volatile uint32_t *>(dmap->getVirtualAddress());
		dmap->release();
		uint16_t vid = id & 0xFFFF, did = id >> 16;
		if (vid == 0x14E4 && (did == 0x4311 || did == 0x4312 || did == 0x4315)) {
			found = true;
			bus = sec;
		}
		break;
	}
	it->release();
	return found;
}

void SMC5920G::findWlan() {
	if (wlanBar || wlanTries >= 30)
		return;
	wlanTries++;
	// the indicator belongs to the WLAN socket (RP04). 1.5.6: if a Broadcom card is physically there (MCFG), only that
	// card is taken - wait for it to register (it does ~1.7 s after the RP02 card); another slot only if RP04 is empty.
	uint32_t rpBus = 0;
	bool rpCard = rootPortBroadcom("RP04", rpBus);
	for (int pass = 0; pass < (rpCard ? 1 : 2) && !wlanBar && wlanTries < 30; pass++) {
	OSDictionary *match = serviceMatching("IOPCIDevice");
	if (!match)
		return;
	OSIterator *it = getMatchingServices(match);
	match->release();
	if (!it)
		return;
	while (OSObject *obj = it->getNextObject()) {
		IOService *pci = OSDynamicCast(IOService, obj);
		if (!pci)
			continue;
		OSData *ven = OSDynamicCast(OSData, pci->getProperty("vendor-id"));
		OSData *dev = OSDynamicCast(OSData, pci->getProperty("device-id"));
		OSData *reg = OSDynamicCast(OSData, pci->getProperty("reg"));
		if (!ven || !dev || !reg || ven->getLength() < 2 || dev->getLength() < 2 || reg->getLength() < 4)
			continue;
		uint32_t hi = *static_cast<const uint32_t *>(reg->getBytesNoCopy());       // phys.hi: bus 23:16, dev 15:11, fn 10:8
		uint32_t bus = (hi >> 16) & 0xFF, dv = (hi >> 11) & 0x1F, fn = (hi >> 8) & 7;
		if (pass == 0 && (!rpCard || bus != rpBus))
			continue;                                  // pass 0: only the card behind RP04
		uint16_t vid = *static_cast<const uint16_t *>(ven->getBytesNoCopy());
		uint16_t did = *static_cast<const uint16_t *>(dev->getBytesNoCopy());
		if (vid != 0x14E4 || (did != 0x4311 && did != 0x4312 && did != 0x4315))
			continue;
		IODeviceMemory *bar = nullptr;
		for (UInt32 i = 0; i < pci->getDeviceMemoryCount(); i++) {
			IODeviceMemory *m = pci->getDeviceMemoryWithIndex(i);
			if (m && (m->getTag() & 0xFF) == 0x10) {
				bar = m;
				break;
			}
		}
		if (!bar || bar->getLength() < 0x4000 || bus == 0)
			continue;
		IODeviceMemory *cm = IODeviceMemory::withRange(0xE0000000ULL + (bus << 20) + (dv << 15) + (fn << 12), 0x100);
		if (!cm)
			continue;
		IOMemoryMap *cmap = cm->map(kIOMapInhibitCache);
		cm->release();
		if (!cmap)
			continue;
		volatile uint8_t *c = reinterpret_cast<volatile uint8_t *>(cmap->getVirtualAddress());
		uint32_t id = *reinterpret_cast<volatile uint32_t *>(c);
		uint8_t pm = 0;
		if (id == (static_cast<uint32_t>(did) << 16 | vid) && (c[0x06] & 0x10)) {  // capability list present
			uint8_t at = c[0x34] & 0xFC;
			for (int n = 0; at >= 0x40 && n < 16; n++) {
				if (c[at] == 0x01) {
					pm = at;
					break;
				}
				at = c[at + 1] & 0xFC;
			}
		}
		if (!pm) {
			IOLog(LOGP "WLAN %04x:%04x at %u:%u.%u: config space not as expected (id %08x), LED off\n", vid, did, bus, dv, fn, id);
			setProperty("wlan-led", "off: card config space not as expected");
			cmap->release();
			wlanTries = 30;
			break;
		}
		IODeviceMemory *sub = IODeviceMemory::withSubRange(bar, 0, 0x4000);
		IOMemoryMap *map = sub ? sub->map(kIOMapInhibitCache) : nullptr;
		if (sub)
			sub->release();
		if (!map) {
			cmap->release();
			continue;
		}
		wlanCfgMap = cmap;
		wlanCfg = c;
		wlanPm = pm;
		wlanDev = did;
		wlanMap = map;
		wlanBar = reinterpret_cast<volatile uint8_t *>(map->getVirtualAddress());
		setProperty("wlan-bar0", static_cast<unsigned long long>(bar->getPhysicalAddress()), 64);
		OSString *ap = OSDynamicCast(OSString, pci->getProperty("acpi-path"));
		const char *path = ap ? ap->getCStringNoCopy() : "";
		const char *tail = path;
		for (const char *q = path; *q; q++)
			if (q[0] == '/' && q[1] == '_' && q[2] == 'S' && q[3] == 'B')
				tail = q;
		snprintf(ledCard, sizeof(ledCard), "14e4:%04x at %u:%u.%u, BAR0 0x%llx, %s%s", did, bus, dv, fn,
				 static_cast<unsigned long long>(bar->getPhysicalAddress()), tail,
				 pass == 0 ? " (WLAN socket)" : " (RP04 has no Broadcom card: other slot)");
		setProperty("wlan-led-card", ledCard);
		IOLog(LOGP "WLAN LED card: %s\n", ledCard);
		break;
	}
	it->release();
	}
}

// 1.5.6: the card's own view of its W_DISABLE# input. b43 b43_is_hw_radio_enabled (802.11 core rev >= 3): MMIO 0x158
// bit 16 set = radio disabled by the hardware switch. Read only when the driver's BAR0 window (PCI config 0x80) points
// at the 802.11 core (IDHIGH 0xFFC core code 0x812) before and after the read; never writes, never moves the window.
void SMC5920G::wlanHwRadio() {
	if (!wlanBar || !wlanCfg)
		return;
	char buf[96];
	int8_t st;
	uint32_t win = *reinterpret_cast<volatile uint32_t *>(wlanCfg + 0x80);
	uint32_t idhi = *reinterpret_cast<volatile uint32_t *>(wlanBar + 0xFFC);
	uint32_t core = (idhi & 0x8FF0) >> 4;
	if (win == 0xFFFFFFFF || idhi == 0xFFFFFFFF)
		return;                                        // 1.5.8: card not answering (just after a wake): no reading
	if (core != 0x812) {
		st = 2;
		snprintf(buf, sizeof(buf), "unknown (driver window 0x%08x on core 0x%03x, not the 802.11 core)", win, core);
	} else {
		uint32_t v = *reinterpret_cast<volatile uint32_t *>(wlanBar + 0x158);
		uint32_t win2 = *reinterpret_cast<volatile uint32_t *>(wlanCfg + 0x80);
		if (win2 != win || v == 0xFFFFFFFF)
			return;                                    // the driver moved the window meanwhile / no answer: next tick
		if (v & 0x10000) {
			if (hwOffTicks < 250)
				hwOffTicks++;
			if (hwOffReads < 2 && ++hwOffReads < 2)
				return;                                // 1.5.8: "off" needs two reads in a row
			st = 0;
		} else {
			hwOffReads = 0;
			hwOffTicks = 0;
			st = 1;
		}
		snprintf(buf, sizeof(buf), st == 0 ? "off: W_DISABLE# active (radio held off in hardware; 0x158 = %08x)" :
				 "on: W_DISABLE# released (0x158 = %08x)", v);
		// 1.5.8: the EC says the WLAN radio is on, the card still sees W_DISABLE# after 4 reads: switch it on again
		if (st == 0 && hwOffTicks >= 4 && radioBits >= 0 && (radioBits & 1) && !asleep &&
			(hwFixTick == 0 || ticks - hwFixTick >= 30) && hwFixes < 5) {
			hwFixTick = ticks ? ticks : 1;
			hwFixes++;
			// 1.5.24: RFST sends nothing here (the EC already says on): the first try is a forced switch, then pulses
			uint32_t fs = 0;
			bool ok = hwFixes == 1 ? forceRadio(0, true, fs) : cycleRadio(0);
			IOLog(LOGP "WLAN: EC radio on but the card still sees W_DISABLE# (0x158 = %08x): %s (%u, %s)\n", v,
				  hwFixes == 1 ? "forced switch on" : "radio power-cycled", hwFixes, ok ? "ok" : "failed");
			radioBits = -1;
			setProperty("wlan-hw-radio-fixes", static_cast<unsigned long long>(hwFixes), 32);
		}
	}
	if (st == hwState)
		return;                                        // 1.5.8: only on / off / unknown changes (was every raw value)
	bool first = hwState < 0;
	hwState = st;
	strlcpy(hwRadioStatus, buf, sizeof(hwRadioStatus));
	setProperty("wlan-hw-radio", hwRadioStatus);
	if (!first || st != 2)
		IOLog(LOGP "WLAN card hardware radio: %s\n", buf);
}

// The EC device (SSDT-RADIO's methods live there), looked up once.
IOACPIPlatformDevice *SMC5920G::ecDevice() {
	if (!ecDevLooked) {
		ecDevLooked = true;
		IORegistryEntry *e = IORegistryEntry::fromPath("IOACPIPlane:/_SB/PCI0/LPCB@1f0000/EC0");
		ecDev = OSDynamicCast(IOACPIPlatformDevice, e);
		if (!ecDev)
			OSSafeReleaseNULL(e);
		if (!ecDev) {                              // 1.5.44: the EC's ACPI nub by its _HID, if the path differs
			if (OSDictionary *m = nameMatching("PNP0C09")) {
				if (OSIterator *it = getMatchingServices(m)) {
					ecDev = OSDynamicCast(IOACPIPlatformDevice, it->getNextObject());
					if (ecDev)
						ecDev->retain();
					it->release();
				}
				m->release();
			}
		}
	}
	return ecDev;
}

// 1.5.44: AppleACPIEC never calls registerService (ioreg "!registered, !matched, active" under EC0), so no matching or
// publish notification ever sees it. Polled once a tick until the gate opens: 0 no EC0 nub (yet), 1 no AppleACPIEC
// client on it, 2 attached but the nub is still busy, 3 attached and idle.
uint32_t SMC5920G::ecAttached() {
	if (!ecDev)
		ecDevLooked = false;                       // look again each tick until the nub is there
	IOACPIPlatformDevice *nub = ecDevice();
	if (!nub)
		return 0;
	bool found = false;
	if (OSIterator *it = nub->getClientIterator()) {
		while (OSObject *o = it->getNextObject())
			if (o->metaCast("AppleACPIEC")) {
				found = true;
				break;
			}
		it->release();
	}
	if (!found)
		return 1;
	return nub->getBusyState() == 0 ? 3 : 2;
}

// 1.5.6: keep the EC's button gates (EC 0x60 bits 0 / 1) set. The EC ignores the wireless / Bluetooth button while its
// gate is clear; _WAK copies \_SB.WLAN / BTEN into them and the S3 resume SMI can leave those at 0. EC0.RFAR (SSDT-RADIO
// v5) sets NVS + EC bits without any SMI. Read with ECRB (no SMI); RFAR at most every 10 s.
bool SMC5920G::radioGates() {
	uint32_t b = 0;
	if (!ecByte(0x60, b))
		return false;
	tickEc(3, b);
	bool fresh = true, changed = static_cast<int32_t>(b) != gateByte;
	gateByte = static_cast<int32_t>(b);
	if ((b & 3) != 3 && (gateLastTick == 0 || ticks - gateLastTick >= 3)) {
		gateLastTick = ticks ? ticks : 1;
		IOACPIPlatformDevice *ec = ecDevice();
		OSObject *res = nullptr;
		uint64_t et0 = latNow();
		IOReturn r = ec ? ec->evaluateObject("RFAR", &res) : kIOReturnNotFound;
		if (ec)
			latEc(et0, "RFAR");                    // 1.5.40
		OSSafeReleaseNULL(res);
		uint32_t after = 0xFF;
		fresh = ecByte(0x60, after);
		if (fresh)
			tickEc(3, after);
		if (r == kIOReturnSuccess)
			gateRearms++;
		else
			gateFails++;
		IOLog(LOGP "radio button gates were closed (EC 0x60 = %02x, %s): EC0.RFAR %s, now %02x\n", b,
			  wakes ? "after a wake" : "since boot", r == kIOReturnSuccess ? "ok" : "failed", after);
		if (fresh)                                 // 1.5.39: not 0xFF when the read back failed
			gateByte = static_cast<int32_t>(after);
		changed = true;
	}
	if (changed) {
		char buf[120];
		snprintf(buf, sizeof(buf), "EC 0x60 = %02x: WiFi button %s, BT button %s; re-armed %u times%s", gateByte & 0xFF,
				 (gateByte & 1) ? "on" : "IGNORED", (gateByte & 2) ? "on" : "IGNORED", gateRearms,
				 gateFails ? " (EC0.RFAR failed)" : "");
		setProperty("radio-gates", buf);
	}
	return fresh;
}

bool SMC5920G::wlanUp(char *why, size_t n) const {
	if (!wlanCfg || !wlanBar) {
		snprintf(why, n, "waiting: no BCM4311 / 4312 found yet");
		return false;
	}
	uint32_t id = *reinterpret_cast<volatile uint32_t *>(wlanCfg);
	if (id != (static_cast<uint32_t>(wlanDev) << 16 | 0x14E4)) {
		snprintf(why, n, "waiting: card config space reads %08x", id);
		return false;
	}
	if (!(wlanCfg[0x04] & 0x02)) {                      // memory decode
		snprintf(why, n, "waiting: card memory decode off (AirPort driver not started?)");
		return false;
	}
	uint16_t pmcsr = *reinterpret_cast<volatile uint16_t *>(wlanCfg + wlanPm + 4);
	if ((pmcsr & 3) != 0) {                             // PMCSR: D0 only
		snprintf(why, n, "waiting: card in power state D%u (AirPort turned off?)", pmcsr & 3);
		return false;
	}
	uint32_t chip = *reinterpret_cast<volatile uint32_t *>(wlanBar + 0x3000);
	if ((chip & 0xFFFF) != 0x4311 && (chip & 0xFFFF) != 0x4312) {
		snprintf(why, n, "off: chipcommon at BAR0+0x3000 reads %08x, not a BCM4311 / 4312", chip);
		return false;
	}
	return true;
}

void SMC5920G::ledPublish(const char *t) {
	if (strcmp(t, ledStatus) == 0)
		return;
	strlcpy(ledStatus, t, sizeof(ledStatus));
	setProperty("wlan-led", ledStatus);
}

// SPROM shadow (16-bit reads): revision in the last word (word 63 for rev 1-3, word 219 for rev 4 / 5); LED bytes
// gpio0-3 at 0x56 / 0x58 (rev 1-4) or 0x76 / 0x78 (rev 5) - ssb_regs.h SSB_SPROM1/4/5_GPIOA/B. A byte of 0xFF means
// "not set": b43 then uses fixed defaults (leds.c b43_led_get_sprominfo): GPIO 0 activity (active low), GPIO 1 radio
// B, GPIO 2 radio A, GPIO 3 off - so the radio light is GPIO 1, active high.
void SMC5920G::ledProbe() {
	volatile uint16_t *sp = reinterpret_cast<volatile uint16_t *>(wlanBar + 0x1000);
	uint32_t rev = sp[63] & 0xFF;
	if (rev < 1 || rev > 3) {
		uint32_t r4 = sp[219] & 0xFF;
		rev = (r4 == 4 || r4 == 5) ? r4 : 0;
	}
	uint32_t off = rev == 5 ? 0x76 : 0x56;
	uint16_t ga = sp[off >> 1], gb = sp[(off + 2) >> 1];
	uint8_t g[4] = {static_cast<uint8_t>(ga & 0xFF), static_cast<uint8_t>(ga >> 8), static_cast<uint8_t>(gb & 0xFF),
					static_cast<uint8_t>(gb >> 8)};
	if (!rev)
		g[0] = g[1] = g[2] = g[3] = 0xFF;
	// radio LED first (3 radio all, 5 radio B, 4 radio A), then associated (10), activity (2), always-on (1)
	static const uint8_t pref[6] = {3, 5, 4, 10, 2, 1};
	int pin = -1;
	for (size_t p = 0; p < 6 && pin < 0; p++)
		for (int i = 0; i < 4; i++)
			if (g[i] != 0xFF && (g[i] & 0x7F) == pref[p]) {
				pin = i;
				break;
			}
	ledAutoB43 = pin < 0;
	ledAutoPin = static_cast<int8_t>(pin < 0 ? 1 : pin);
	ledAutoLow = pin < 0 ? false : (g[pin] & 0x80) != 0;
	char buf[120];
	snprintf(buf, sizeof(buf), "SPROM rev %u, LED bytes %02x %02x %02x %02x -> GPIO %d active %s (%s)", rev, g[0], g[1], g[2],
			 g[3], ledAutoPin, ledAutoLow ? "low" : "high", ledAutoB43 ? "b43 default" : "from the SPROM");
	setProperty("wlan-led-sprom", buf);
	IOLog(LOGP "WLAN LED: %s\n", buf);
}

// put a pin we drove back the way the card had it (control, output, enable bits as first seen)
void SMC5920G::ledRestore(int pin) {
	uint32_t bit = 1U << pin;
	if (!(ledTouched & bit) || !wlanBar)
		return;
	volatile uint32_t *cc = reinterpret_cast<volatile uint32_t *>(wlanBar + 0x3000);
	boolean_t ints = ml_set_interrupts_enabled(FALSE);
	uint64_t lt0 = mach_absolute_time();           // 1.5.40: both clock reads inside the window
	cc[0x68 >> 2] = (cc[0x68 >> 2] & ~bit) | (ledOrigEn & bit);
	cc[0x64 >> 2] = (cc[0x64 >> 2] & ~bit) | (ledOrigOut & bit);
	cc[0x6C >> 2] = (cc[0x6C >> 2] & ~bit) | (ledOrigCtl & bit);
	uint64_t lt1 = mach_absolute_time();
	ml_set_interrupts_enabled(ints);
	latIrq(lt0, lt1);
	ledTouched &= static_cast<uint8_t>(~bit);
}

void SMC5920G::wlanLed() {
	if (ledOff)                                        // WlanLed = 0 / -smc5920g-noled
		return;
	findWlan();
	char why[120];
	if (!wlanBar) {
		if (wlanTries >= 30)
			ledPublish("off: no BCM4311 / 4312 card found (RP04, RP02)");
		return;
	}
	if (!wlanUp(why, sizeof(why))) {
		ledState = -1;                                 // card off (AirPort powered down) or asleep: retry later
		ledPublish(why);
		return;
	}
	wlanHwRadio();
	if (ledAutoPin < 0)
		ledProbe();
	uint8_t user = ledUser;
	uint8_t pick = user != 0xFF ? user : ledCfgPin;    // automatic: the confirmed pin of this model, else SPROM / b43
	int pin = pick != 0xFF ? (pick & 3) : ledAutoPin;
	bool low = pick != 0xFF ? (pick & 0x80) != 0 : ledAutoLow;
	if (pin != ledPin || low != ledActiveLow) {
		if (ledPin >= 0 && pin != ledPin)
			ledRestore(ledPin);
		ledPin = static_cast<int8_t>(pin);
		ledActiveLow = low;
		ledState = -1;
		char buf[96];
		snprintf(buf, sizeof(buf), "GPIO %d, active %s (%s)", pin, low ? "low" : "high",
				 user != 0xFF ? "set in the pane / menu" : ledCfgPin != 0xFF ? "automatic: WlanLedPin, confirmed on the 5920G" :
				 ledAutoB43 ? "b43 default, SPROM has none" : "from the SPROM");
		setProperty("wlan-led-pin", buf);
		setProperty("wlan-led-gpio", static_cast<unsigned long long>(pin | (low ? 0x80 : 0)), 32);
		IOLog(LOGP "WLAN LED: %s\n", buf);
	}
	int8_t want = ledMode == 1 ? 1 : ledMode == 2 ? 0 : (radioBits >= 0 && (radioBits & 1)) ? 1 : 0;
	// re-assert every 10 s as well: an AirPort power cycle re-initialises the chip's GPIO block
	if (want == ledState && (ticks % 10) != 0)
		return;
	uint32_t bit = 1U << ledPin;
	volatile uint32_t *cc = reinterpret_cast<volatile uint32_t *>(wlanBar + 0x3000);
	bool level = (want != 0) != ledActiveLow;
	boolean_t ints = ml_set_interrupts_enabled(FALSE);
	uint64_t lt0 = mach_absolute_time();           // 1.5.40
	uint32_t ctl = cc[0x6C >> 2];
	uint32_t out = cc[0x64 >> 2];
	uint32_t en = cc[0x68 >> 2];
	if (!(ledTouched & bit)) {                         // first touch of this pin: remember how the card had it
		ledOrigCtl = (ledOrigCtl & ~bit) | (ctl & bit);
		ledOrigOut = (ledOrigOut & ~bit) | (out & bit);
		ledOrigEn = (ledOrigEn & ~bit) | (en & bit);
		ledTouched |= static_cast<uint8_t>(bit);
	}
	if (ctl & bit)
		cc[0x6C >> 2] = ctl & ~bit;                    // pin owned by chipcommon (not the MAC core)
	uint32_t nout = level ? (out | bit) : (out & ~bit);
	if (nout != out)
		cc[0x64 >> 2] = nout;
	if (!(en & bit))
		cc[0x68 >> 2] = en | bit;
	uint32_t rc = cc[0x6C >> 2], ro = cc[0x64 >> 2], re = cc[0x68 >> 2];
	uint64_t lt1 = mach_absolute_time();
	ml_set_interrupts_enabled(ints);
	latIrq(lt0, lt1);
	if (want != ledState) {
		ledWrites++;
		char buf[120];
		snprintf(buf, sizeof(buf), "%s: GPIO %d driven %s (gpio control %x, out %x, enable %x; was %x / %x / %x)",
				 ledMode == 1 ? "on (always on)" : ledMode == 2 ? "off (always off)" : want ? "on (radio on)" : "off (radio off)",
				 ledPin, level ? "high" : "low", rc, ro, re, ctl, out, en);
		ledPublish(buf);
	}
	ledState = want;
}

void SMC5920G::timerFired() {
	if (asleep) {
		// between WillSleep and HasPoweredOn nothing runs; the 30 s fallback armed at WillPowerOn resumes polling
		// if HasPoweredOn never arrives (it always should)
		if (!resumeFallback)
			return;
		asleep = false;
		resumeFallback = false;
		woke = true;
		wakeAge = 0;
		radioBits = -1;
		IOLog(LOGP "wake #%u: no kIOMessageSystemHasPoweredOn 30 s after the wake started, polling resumed\n", wakes);
	}
	if (!ecReady) {                                // 1.5.42: the EC gate, checked once a tick until it opens
		uint64_t now = 0;
		absolutetime_to_nanoseconds(mach_absolute_time(), &now);
		bool fb = now >= 30000000000ULL;            // 30 s after boot: open whatever AppleACPIEC / ECOK say
		uint32_t att = ecAttached();               // 1.5.44: polled (see the header)
		UInt32 ok = 0;
		bool noOk = false;
		if (att == 3 && acpi && acpi->evaluateInteger("\\_SB.ECOK", &ok) != kIOReturnSuccess) {
			ok = 1;                                // no ECOK in this DSDT: the attached, idle driver alone decides
			noOk = true;
		}
		if ((att == 3 && ok) || fb) {
			ecReady = true;
			uint64_t ms = now > ecStartNs ? (now - ecStartNs) / 1000000ULL : 0;
			char why[96];
			snprintf(why, sizeof(why), "%u.%u s after start (%s)", static_cast<unsigned>(ms / 1000),
					 static_cast<unsigned>((ms % 1000) / 100), att == 3 && ok ? (noOk ? "AppleACPIEC attached, no ECOK" :
					 "AppleACPIEC attached, ECOK=1") : att == 3 ? "fallback, ECOK still 0" : att == 2 ?
					 "fallback, EC0 still busy" : att == 1 ? "fallback, no AppleACPIEC" : "fallback, no EC0 nub");
			setProperty("ec-ready", why);
			IOLog(LOGP "EC ready %s\n", why);
			if (guardFan && fanCtl && fanReg != 0xFF)  // 1.5.53: taken while the gate was shut, so never logged
				IOLog(LOGP "thermal guard: fan floor level 4 now in force (EC ready; cores %d C)\n",
					  static_cast<int>(cpuDie));
		}
	}
	if (!lateDone && ticks >= LateTicks && ecReady)
		lateInit();
	for (size_t i = 0; i < MaxCpu; i++)            // 1.5.40: the rendezvous runs with interrupts off on every core;
		latCpuIn[i] = 0;                           // its window is the cores' own clock reads, max(exit) - min(entry)
	mp_rendezvous_no_intrs(readCoreTemp, this);
	uint64_t lt0 = 0, lt1 = 0;
	for (size_t i = 0; i < MaxCpu; i++) {
		uint64_t in = latCpuIn[i], out = latCpuOut[i];
		if (!in)
			continue;
		if (!lt0 || in < lt0) lt0 = in;
		if (out > lt1) lt1 = out;
	}
	if (lt0)
		latIrq(lt0, lt1);
	hpetSample();
	if (verifyPending) {
		uint32_t back = 0;
		if (ecByte(CrMagic, back)) {
			verifyPending = false;
			if (back == CrumbMagic)
				setProperty("sleep-trace", traceReg ? "on: EC RAM 0xF0-0xFE, PM trace handler registered" :
					"on: EC RAM 0xF0-0xFE (PM trace handler taken)");
			if (back != CrumbMagic) {
				pm2Dead = true;
				setProperty("sleep-trace", "off: EC port 0x68/0x6C write not seen at EC RAM 0xF0");
				IOLog(LOGP "EC trace port check failed (0xF0 reads 0x%x), sleep trace off\n", back);
			}
		}
	}
	int32_t m = 0;
	for (size_t i = 0; i < MaxCpu; i++)
		if (coreTemp[i] > m) m = coreTemp[i];
	cpuDie = m;
	uint32_t vid = perfRaw[0] & 0x7F;
	if (vid) {
		uint64_t uv = 712500ULL + 12500ULL * vid;               // microvolts
		vcoreFp2e = static_cast<uint32_t>((uv * 16384ULL) / 1000000ULL);
	}

	UInt32 v = 0;
	uint64_t et0 = latNow();
	IOReturn tr = acpi && ecReady ? acpi->evaluateInteger("TCPU", &v) : kIOReturnNotReady;   // 1.5.42 gate
	if (acpi && ecReady)
		latEc(et0, "TCPU");                        // 1.5.40
	if (tr == kIOReturnSuccess && v > 0 && v <= 0xFF) {
		tickEc(1, v);                              // 1.5.39: TCPU is EC 0x58 (CTMP), for ecLive
		if (v < 128)
			cpuProx = static_cast<int32_t>(v);
	}

	findGpu();
	if ((ticks % 2) == 0) {
		uint32_t e = 0;
		if (ecByte(0x59, e)) {
			tickEc(2, e);
			if (e > 0 && e < 128)
				ecGpuTemp = static_cast<int32_t>(e);
		}
	}
	if (gpuTherm) {
		uint32_t g = *gpuTherm;
		gpuRaw = g;
		if (g > 0 && g < 128)
			gpuTemp = static_cast<int32_t>(g);
	} else if (ecGpuTemp > 0) {
		gpuTemp = ecGpuTemp;
	}

	if ((ticks % 2) == 0 || radioDirty) {
		radioDirty = false;
		if (!wmiOn)
			pollRadios();
		wlanLed();
	} else {
		radioGates();                              // 1.5.8: the button gates every tick
	}
	btTick();
	if ((ticks % 2) == 0) {                        // 1.5.3: live for the menu bar app (was every EcDumpSec)
		static const char tkey[3][16] = {"gpu-temp", "ec-cpu-temp", "ec-gpu-temp"};
		uint32_t tv[3] = {static_cast<uint32_t>(gpuTemp), static_cast<uint32_t>(cpuProx), static_cast<uint32_t>(ecGpuTemp)};
		for (size_t i = 0; i < 3; i++)
			if (tempPub[i] != tv[i]) {
				tempPub[i] = tv[i];
				setProperty(tkey[i], static_cast<unsigned long long>(tv[i]), 32);
			}
	}

	if ((ticks % 10) == 0 || (mchCalMul != 0 && (ticks % 2) == 0))
		pollMch();

	perfSample();
	gpuClocks();
	thermalGuard();                                // 1.5.48: its duty reaches the MSR in the next tick's rendezvous
	if (wmiOn)
		pollRadios();                              // SMC8730G: firmware calls only after the guard has run
	quietFlush();                                  // 1.5.43
#ifndef SMC5920G_LEO
	gpuGuard();                                    // 1.5.36
#endif
	if ((ticks % 2) == 1)
		plimitSync();
	// 1.5.46 (a): the fan only after this tick's clock steps (modulation above, the speed limit in plimitSync): the
	// guard's floor (FANL 4) and the fan poll (FANS, and FANL when a floor or the idle curve moves). A FANL stall (2 s
	// on the owner's 10.8 boot) can no longer hold back a clock step the guard decided in the same tick.
	if (fanVerifyAt && (guardFanDue || guardFan))
		fanVerifyAt = 0;                           // review of 1.5.48: no extra EC call in a tick with the guard's floor
	if (fanVerifyAt && fanVerifyAt != (ticks ? ticks : 1))
		fanVerify();                               // 1.5.47 (6b): last tick's fan write, read back (ECRB 0x5E)
	if (guardFanDue) {
		guardFanDue = false;
		if (fanCtl && fanReg != 0xFF)
			fanControl();
	}
	if (fanReg != 0xFF && (ticks % fanPoll) == 0) {
		if (fanEc)
			pollFanEc();
		else
			pollFan();
	}

	bool snapNow = ecReady && (ticks % 10) == 0 && ((ecSnapDue && ticks >= 10) || (dumpEvery && (ticks % dumpEvery) == 0));
	if ((ticks % 10) == 0) {                       // 1.5.39: the temperatures are published on change, every 2 s
		setProperty("gpu-raw-0x20400", static_cast<unsigned long long>(gpuRaw), 32);
		setProperty("gpu-search", static_cast<unsigned long long>(gpuTherm ? 0x1000 + gpuTries : gpuTries), 32);
		if (snapNow) {                             // 1.5.42: was ticks == 10, now the first ready tick from 10 on
			ecSnapDue = false;
			ecSnapshot();
		}
	}
	if ((ticks % 2) == 1) {                        // 1.5.39: EC 0x51 every 2 s (was every second), before ecLive
		uint32_t bl = 0;
		if (ecByte(0x51, bl)) {
			tickEc(0, bl);
			if (bl <= 9 && bl != ecBl) {
				ecBl = bl;
				setProperty("ec-backlight", static_cast<unsigned long long>(bl), 32);
			}
		}
	}
	if ((ticks % 10) == 5 && ecSweep >= 0x100)
		ecLive();
	if (ecSweep < 0x100 && !snapNow)
		ecSweepStep();                             // 1.5.25: the rest of a running sweep, 16 bytes a tick
	if (lateDone && !pciCount && (ticks % 10) == 5 && loadPciNames() && lastValid)
		publishLastRecord();                       // names for last-sleep's busy mask once PCITopLevel exists
	if (woke) {
		wakeAge++;
		if (wakeAge == 3)
			afterWake();                           // HasPoweredOn + 5 s
		else if (wakeAge == 6 || wakeAge == 20 || wakeAge == 36 || wakeAge == 52)
			btWakeCheck(wakeAge == 6 ? 0 : wakeAge == 20 ? 1 : wakeAge == 36 ? 2 : 3);   // 1.5.8: + ~8 / 22 / 38 / 54 s
		else if (wakeAge >= 58) {
			setStage(7);                           // HasPoweredOn + 60 s: this wake is complete
			woke = false;
		}
	}
	if (powerLogIn > 0 && --powerLogIn == 0)
		logPower("after wake");
	if (lwLog) {
		lwLog = false;
		char buf[200];
		snprintf(buf, sizeof(buf), "EC status before sleep %02x, %u quer%s dropped (%02x %02x %02x %02x), GPE0_STS %08x -> %08x; "
			"at wake GPE0_STS %08x, PM1_STS %04x, EC status %02x", lwEcSleep, lwN, lwN == 1 ? "y" : "ies", lwCodes[0], lwCodes[1],
			lwCodes[2], lwCodes[3], lwGpe0, lwGpe1, lwGpeWake, lwPm1Wake, lwEcWake);
		setProperty("lid-wake-test", buf);
		IOLog(LOGP "lid wake test: %s\n", buf);
	}
	lidTick();
	batteryNudge();
	heartbeat();                                   // 1.5.53
	latPublish();                                  // 1.5.40
	ticks++;
	timer->setTimeoutMS(TimerMs);
}

static bool anyService(OSDictionary *m) {
	if (!m)
		return false;
	OSIterator *it = IOService::getMatchingServices(m);
	bool have = it && it->getNextObject();
	OSSafeReleaseNULL(it);
	m->release();
	return have;
}

// 1.5.27: see the version note
void SMC5920G::batteryNudge() {
	if (batDone || ticks > 240 || ticks % 2)       // 1.5.30: 240 s (was 90)
		return;
	if (anyService(serviceMatching("AppleSmartBattery"))) {
		batDone = 1;
		if (batNudges)                             // 1.5.39: the retry count here, the retry itself logged once
			IOLog(LOGP "battery: AppleSmartBattery there %u s after start (SMCBatteryManager tried again %u times)\n",
				  ticks, batNudges);
		else
			IOLog(LOGP "battery: AppleSmartBattery there %u s after start\n", ticks);
		setProperty("battery-start-sec", static_cast<unsigned long long>(ticks), 32);
		return;
	}
	if (ticks == 240) {
		batDone = 1;
		IOLog(LOGP "battery: no AppleSmartBattery 4 minutes after start (%u retries of SMCBatteryManager)\n", batNudges);
		return;
	}
	// 1.5.30: at 8, 16 and 24 s as before, then every 40 s (kextd can take minutes on a fresh install)
	if (batNudges >= 8 || (batNudges < 3 ? (ticks % 4) != 0 || ticks < 8 : (ticks % 40) != 0) ||
		!anyService(nameMatching("AppleSMC")))
		return;
	batNudges++;
	publishResource("SMC5920G-AppleSMC");
	if (batNudges == 1)                            // 1.5.39: once per boot (up to 8 tries; the result line gives the count)
		IOLog(LOGP "battery: AppleSMC is up, no AppleSmartBattery yet: trying SMCBatteryManager again (up to 8 times)\n");
}

// 1.5.13: how long the firmware's own brightness method takes (same level written back)
void SMC5920G::bcmTest() {
	const IORegistryPlane *pl = IORegistryEntry::getPlane("IOACPIPlane");
	IORegistryEntry *root = IORegistryEntry::fromPath("IOACPIPlane:/_SB/PCI0");
	if (!pl || !root) {
		if (root)
			root->release();
		return;
	}
	IOACPIPlatformDevice *lcd = nullptr;
	IORegistryIterator *it = IORegistryIterator::iterateOver(root, pl, kIORegistryIterateRecursively);
	while (it) {
		IORegistryEntry *e = it->getNextObject();
		if (!e)
			break;
		const char *n = e->getName();
		if (!n || strcmp(n, "LCD") != 0)
			continue;
		IORegistryEntry *par = e->getParentEntry(pl), *gp = par ? par->getParentEntry(pl) : nullptr;
		const char *pn = par ? par->getName() : nullptr, *gn = gp ? gp->getName() : nullptr;
		if (pn && gn && strcmp(pn, "VGA") == 0 && strncmp(gn, "PEGP", 4) == 0) {
			lcd = OSDynamicCast(IOACPIPlatformDevice, e);
			break;
		}
	}
	UInt32 cur = 0;
	IORegistryEntry *pe = IORegistryEntry::fromPath("IOACPIPlane:/_SB/PNLF");
	IOACPIPlatformDevice *pnlf = OSDynamicCast(IOACPIPlatformDevice, pe);
	if (lcd && pnlf && lcd->evaluateInteger("_BQC", &cur) == kIOReturnSuccess && cur >= 10 && cur <= 100) {
		uint32_t ms[3] = {0, 0, 0}, busy[3] = {0, 0, 0};
		IOReturn r = kIOReturnSuccess;
		for (int i = 0; i < 3 && r == kIOReturnSuccess; i++) {
			OSNumber *a = OSNumber::withNumber(static_cast<unsigned long long>(cur), 32);
			if (!a)
				break;
			OSObject *params[1] = {a}, *res = nullptr;
			uint64_t t0 = 0, t1 = 0;
			absolutetime_to_nanoseconds(mach_absolute_time(), &t0);
			r = pnlf->evaluateObject("TBCM", &res, params, 1);
			absolutetime_to_nanoseconds(mach_absolute_time(), &t1);
			a->release();
			OSNumber *n = OSDynamicCast(OSNumber, res);
			busy[i] = n ? n->unsigned32BitValue() : 0xFFFF;
			if (res)
				res->release();
			ms[i] = static_cast<uint32_t>((t1 - t0) / 1000ULL);
		}
		char t[128];
		if (r == kIOReturnSuccess)
			snprintf(t, sizeof(t), "port write of level %u took %u, %u, %u us; EC busy after it %u, %u, %u x 100 us", static_cast<unsigned>(cur),
					 ms[0], ms[1], ms[2], busy[0], busy[1], busy[2]);
		else
			snprintf(t, sizeof(t), "PNLF.TBCM failed (0x%x): SSDT-BKLT older than v7 (firmware _BCM in use)", static_cast<unsigned>(r));
		setProperty("bcm-test", t);
		IOLog(LOGP "brightness method test: %s\n", t);
	} else {
		setProperty("bcm-test", !lcd ? "LCD device not found under PEGP.VGA" : !pnlf ? "PNLF not found" : "_BQC failed");
		IOLog(LOGP "brightness method test: %s\n", !lcd ? "LCD device not found under PEGP.VGA" : !pnlf ? "PNLF not found" : "_BQC failed");
	}
	if (pe)
		pe->release();
	if (it)
		it->release();
	root->release();
}

// 1.5.12: the EC's power bytes, for the "battery full after sleep" report
void SMC5920G::logPower(const char *when) {
	uint32_t b40 = 0xFFF, b71 = 0xFFF, b72 = 0xFFF, cl = 0, ch = 0, rl = 0, rh = 0, fl = 0, fh = 0;
	if (!ecByte(0x40, b40) || !ecByte(0x71, b71) || !ecByte(0x72, b72))
		return;
	ecByte(0x7E, cl); ecByte(0x7F, ch); ecByte(0x80, rl); ecByte(0x81, rh); ecByte(0x88, fl); ecByte(0x89, fh);
	IOLog(LOGP "EC power %s: 0x40 = %02x (AC %u), 0x71 = %02x (present %u, full %u), 0x72 = %02x (charging %u), current %d mA, "
		  "remaining %u of %u mAh\n", when, b40, b40 & 1, b71, b71 & 1, (b71 >> 1) & 1, b72, b72 & 1,
		  static_cast<int>(static_cast<int16_t>(cl | (ch << 8))), rl | (rh << 8), fl | (fh << 8));
	char t[96];
	snprintf(t, sizeof(t), "%s: AC %u, full %u, charging %u, %d mA, %u of %u mAh", when, b40 & 1, (b71 >> 1) & 1, b72 & 1,
			 static_cast<int>(static_cast<int16_t>(cl | (ch << 8))), rl | (rh << 8), fl | (fh << 8));
	setProperty("ec-power", t);
}

// IOPMrootDomain::receivePowerNotification(UInt32) by its exported symbol (in the IOKit KPI of 10.6 - 10.11, checked):
// the method is virtual in the 10.6 headers and -fapple-kext would call it through a 10.6 vtable slot (0x270), which is
// not where later systems have it.
extern IOReturn rdReceivePowerNotification(IOPMrootDomain *self, UInt32 msg) asm("__ZN14IOPMrootDomain24receivePowerNotificationEj");

// 1.5.12: lid switch = ICH8M GPIO 6 (the pin \_SB.LID._LID returns), high = open
void SMC5920G::lidTick() {
	if (!lidOn)
		return;
	int open = (inb8(0x118C) >> 6) & 1;
	if (lidNow) {
		lidNow = false;
		lidPin = open;
		lidSame = 1;
	} else if (open != lidPin) {
		lidPin = open;
		lidSame = 0;
		return;
	}
	if (lidSame < 2) {
		if (++lidSame < 2)
			return;
		setProperty("lid-open", open ? kOSBooleanTrue : kOSBooleanFalse);
	}
	if (open == lidSent)
		return;
	IOPMrootDomain *rd = getPMRootDomain();
	if (!rd)
		return;
	OSObject *cs = rd->copyProperty("AppleClamshellState");
	bool known = cs == kOSBooleanTrue || cs == kOSBooleanFalse, rdClosed = cs == kOSBooleanTrue;
	if (cs)
		cs->release();
	bool first = lidSent < 0;
	lidSent = open;
	if (known && rdClosed == !open) {
		if (!first)
			IOLog(LOGP "lid %s: OS X already knows (AppleACPILid / GPE 0x16)\n", open ? "opened" : "closed");
		setProperty("lid-source", "firmware GPE 0x16 (AppleACPILid)");
		return;
	}
	if (first && open && !known)                   // lid open and OS X has no clamshell state at all: nothing to say
		return;
	IOLog(LOGP "lid %s: OS X was not told (AppleClamshellState %s), sending the clamshell notification\n",
		  open ? "opened" : "closed", !known ? "missing" : rdClosed ? "closed" : "open");
	setProperty("lid-source", "SMC5920G (GPIO 6 polled; GPE 0x16 silent)");
	rdReceivePowerNotification(rd, open ? kIOPMClamshellOpened : kIOPMClamshellClosed);
}

// 1.5.46: the guard's duty levels in eighths (0 = no modulation) and as text: 87.5 - 50 % the cores' band, 25 % emergency
static const uint8_t GuardDutyE[6] = {8, 7, 6, 5, 4, 2};
static const char GuardPct[6][8] = {"100 %", "87.5 %", "75 %", "62.5 %", "50 %", "25 %"};

// 1.5.48: the EC sensor for a log line: "n/a" before it has read (it reads 0 for ~30 s after every boot), else "N C"
static const char *ecTxt(char *b, size_t n, int32_t ec) {
	if (ec < 30)
		snprintf(b, n, "n/a");
	else
		snprintf(b, n, "%d C", static_cast<int>(ec));
	return b;
}

// 1.5.37: the P-state limit on ladder rung lvl: 0, 1, 2, 4, 6, then top, never above top (PLimitHot / the plugin's last)
static uint32_t plimitStepAt(uint32_t lvl, uint32_t top) {
	static const uint8_t rung[5] = {0, 1, 2, 4, 6};
	uint32_t v = lvl < 5 ? rung[lvl] : top;
	return v > top ? top : v;
}

// 1.3.3: keep ACPI_SMC_PlatformPlugin's CPU P-state limit where a real SMC would put it (see the header).
// Runs every 2 s on our timer work loop; callPlatformFunction(wait) runs the plugin's handler on its own gate.
void SMC5920G::plimitSync() {
	if (!plimitOn || !plimitSym)
		return;
	if (plimitWait) {                              // back-off after a failed call / while the plugin is not there
		plimitWait--;
		return;
	}
	if (!platPlugin) {
		OSDictionary *m = serviceMatching("ACPI_SMC_PlatformPlugin");
		if (m) {
			OSIterator *it = getMatchingServices(m);
			m->release();
			if (it) {
				platPlugin = OSDynamicCast(IOService, it->getNextObject());
				if (platPlugin)
					platPlugin->retain();
				it->release();
			}
		}
		if (!platPlugin) {
			plimitWait = 2;                        // look again in 6 s (X86PlatformPlugin systems never get one)
			return;
		}
	}
	if (!pstN) {                                   // the plugin's P-states (MHz first in each 24-byte entry)
		OSObject *o = platPlugin->copyProperty("PerformanceStateArray");
		if (OSArray *a = OSDynamicCast(OSArray, o))
			for (unsigned i = 0; i < a->getCount() && pstN < 16; i++)
				if (OSData *d = OSDynamicCast(OSData, a->getObject(i)))
					if (d->getLength() >= 4)
						pstMHz[pstN++] = *static_cast<const uint32_t *>(d->getBytesNoCopy());
		if (o) o->release();
	}
	// 1.5.23: stepping controller on the hottest core. 1.5.26: and on the thermal guard's sensor (the hotter of the
	// cores and EC CTMP), so the P-states slow down before the clock modulation is needed (see the header)
	plimitCalls++;
	int32_t t = cpuDie;
	int32_t g = ecLast;                            // 1.5.38: for the log line only
	uint32_t top = plimitHot;
	if (pstN > 1 && top > pstN - 1)
		top = pstN - 1;
	plimitTop = top;
	// 1.5.37: the limit climbs a ladder of steps 1, 2, 4, 6 (capped at PLimitHot) and comes back one rung after
	// PLimitRelN samples in a row at or under PLimitCoolC (any warmer sample starts the count over).
	// 1.5.38: on the cores, one rung up at most every GuardStepS. Review: the EC climbs it too from GuardEcC - 3 and
	// holds it while over GuardEcC - GuardRelC, so the ladder steps down before the EC backstop's modulation
	int32_t ecL = guardEcLine();
	bool ecHot = guardOn && ecLast >= 30 && ecLast >= ecL - 3;
	// 1.5.45: held while the EC is within max(3, GuardRelC - 3) C of its trigger (GuardEcC - 3): at least 3 C
	int32_t ecRel = guardRelC > 6 ? static_cast<int32_t>(guardRelC) : 6;
	bool ecHold = guardOn && ecLast >= 30 && ecLast > ecL - ecRel;
	// 1.5.45: the cores step back at or under the lower of PLimitCoolC and PLimitHotC - 3
	int32_t coolL = static_cast<int32_t>(plimitCoolC) < static_cast<int32_t>(plimitHotC) - 3 ?
		static_cast<int32_t>(plimitCoolC) : static_cast<int32_t>(plimitHotC) - 3;
	// 1.5.45: each step is held 30 s before a step back, unless both sensors are more than 10 C under the first trigger
	bool farCool = t < static_cast<int32_t>(plimitHotC) - 10 && !(guardOn && ecLast >= 30 && ecLast >= ecL - 3 - 10);
	uint32_t relHold = farCool ? 5 : 30;
	uint32_t lvlTop = 0;
	while (plimitStepAt(lvlTop, top) < top)
		lvlTop++;
	if (plimitLvl > lvlTop)
		plimitLvl = lvlTop;
	if (t >= 30 && t <= 125) {
		if (t >= static_cast<int32_t>(plimitHotC) || ecHot) {
			plimitCoolN = 0;
			if (plimitLvl < lvlTop && ticks - plimitChgAt >= guardStepS) {
				if (!plimitLvl)
					throttleEvents++;
				plimitLvl++;
				uint32_t s = plimitStepAt(plimitLvl, top);
				if (s > plimitWant)
					plimitWant = s;
				plimitChgAt = ticks;
			}
		} else if (t <= coolL && plimitWant && !ecHold) {
			// 1.5.44 (b): back one P-state at a time (not a rung, never two); 1.5.45: at least 30 s after the last
			// change (5 s when far under, see above)
			if (++plimitCoolN >= plimitRelN && ticks - plimitChgAt >= relHold) {
				plimitCoolN = 0;
				plimitWant--;
				while (plimitLvl && plimitStepAt(plimitLvl, top) > plimitWant)
					plimitLvl--;                   // the next step up goes to the rung above
				plimitChgAt = ticks;
				riseBlankTo = ticks + 3;           // 1.5.44 (a)
			}
		} else {
			plimitCoolN = 0;                       // between the lines: hold the step, do not count
		}
	}
	if (plimitWant > top)
		plimitWant = top;                          // 1.5.44: the step itself, not the rung (see above)
	if (plimitWant)
		throttleSec += 2;
	// 1.5.31: one log line when the limit changes, at most every 30 s (156 steps against 14 lines on 28 Nov), and always
	// when it starts or ends
	if (plimitWant != plimitLogVal) {              // 1.5.43: first in full, then quietFlush
		uint32_t mhz = plimitWant < pstN ? pstMHz[plimitWant] : 0;
		char now[32];
		snprintf(now, sizeof(now), "step %u (%u MHz)", plimitWant, plimitWant ? mhz : 0);
		char eb[12];
		if (quietFirst(2, now, !plimitWant || !plimitLogVal))   // 1.5.44b: start and end always in full
			IOLog(LOGP "CPU speed limit: step %u (%u MHz), cores %d C (sensor %s)\n", plimitWant, plimitWant ? mhz : 0, t,
				  ecTxt(eb, sizeof(eb), g));
		plimitLogVal = plimitWant;
		plimitLogAt = plimitCalls;
	}
	uint32_t was = plimitRead();
	plimitNow = was;
	plimitPublish(t);
	if (was == plimitWant)
		return;
	// the same value again only now and then: every 30 s while the plugin shows no limit of its own (a keep-alive),
	// every 10 s while it shows a different one (something else may be holding it there)
	if (plimitLastSend && plimitWant == plimitLastVal && plimitCalls - plimitLastSend < (was == 0xFF ? 15u : 5u))
		return;
	struct {
		uint16_t version, size;
		uint32_t cpu, gpu, mem;
	} pl {1, 16, plimitWant, 0, 0};
	IOReturn r = platPlugin->callPlatformFunction(plimitSym, true, &pl, nullptr, nullptr, nullptr);
	plimitSent++;
	plimitLastSend = plimitCalls;
	plimitLastVal = r == kIOReturnSuccess ? plimitWant : 0xFF;   // a failed call is tried again after the back-off
	setProperty("plimit-plugin-was", static_cast<unsigned long long>(was), 32);
	setProperty("plimit-cpu", static_cast<unsigned long long>(plimitWant), 32);
	setProperty("plimit-sent", static_cast<unsigned long long>(plimitSent), 32);
	setProperty("plimit-result", static_cast<unsigned long long>(static_cast<uint32_t>(r)), 32);
	char pnow[32];
	snprintf(pnow, sizeof(pnow), "had %u, sent %u, result 0x%x", was, plimitWant, r);
	if ((plimitSent <= 3 || r != kIOReturnSuccess || (was == 0 || was == 0xFF) != (plimitWant == 0)) && quietFirst(3, pnow))
		IOLog(LOGP "CPU P-state limit: platform plugin had %u, sent %u (die %d C), result 0x%x\n", was, plimitWant, cpuDie, r);
	if (r != kIOReturnSuccess) {
		plimitFails++;
		plimitWait = plimitFails < 5 ? 5 : 30;     // 10 s, later 60 s between retries
	} else {
		plimitFails = 0;
	}
}

// 1.5.23: the plugin's CPU P-state limit as it has it now (0xFF when it publishes none)
uint32_t SMC5920G::plimitRead() {
	uint32_t v = 0xFF;
	OSObject *o = platPlugin->copyProperty("CPUPLimit");
	if (OSNumber *n = OSDynamicCast(OSNumber, o))
		v = n->unsigned32BitValue();
	if (o) o->release();
	if (v != 0xFF)
		return v;
	o = platPlugin->copyProperty("IOPPFDiagDict");          // 10.9: {"CPUPLimitDict" = {"currentLimit" = n, ...}}
	if (OSDictionary *d = OSDynamicCast(OSDictionary, o))
		if (OSDictionary *c = OSDynamicCast(OSDictionary, d->getObject("CPUPLimitDict")))
			if (OSNumber *n = OSDynamicCast(OSNumber, c->getObject("currentLimit")))
				v = n->unsigned32BitValue();
	if (o) o->release();
	return v;
}

void SMC5920G::plimitPublish(int32_t t) {
	uint32_t lim = plimitNow != 0xFF ? plimitNow : plimitWant;
	uint32_t mhz = lim < pstN ? pstMHz[lim] : 0;
	int32_t gc = static_cast<int32_t>(guardC), rel = static_cast<int32_t>(guardRelC);
	char txt[160];
	// 1.5.38: the P-state limit and the modulation decide on the cores; the sensor (EC) only as a backstop
	if (!lim && !guardStage)
		snprintf(txt, sizeof(txt), "full speed: cores %d C, sensor %d C; slows down from %u C (cores)", t, ecLast, plimitHotC);
	else if (!guardStage) {
		const char *why = !plimitWant ? "held by the platform plugin" : t > static_cast<int32_t>(plimitCoolC) ?
			"held by the cores" : ecLast > guardEcLine() - rel ? "held by the sensor" : "speeding up one step at a time";
#ifdef SMC5920G_LEO
		why = "held by PLimitSync-Leopard";            // it decides on the cores alone (PLimitHotC / PLimitCoolC)
#endif
		snprintf(txt, sizeof(txt), "slowed to %u MHz to cool down: cores %d C, sensor %d C; full speed again below %u C "
				 "(cores): %s", mhz, t, ecLast, plimitCoolC + 1, why);
	} else {
		int32_t off = guardStage == 2 ? 2 : 0;         // the stage's release lines (cores, sensor)
		snprintf(txt, sizeof(txt), "slowed to %u MHz x %s (clock modulation): cores %d C, sensor %d C; eases below %d C "
				 "(cores) and %d C (sensor)", lim && mhz ? mhz : static_cast<uint32_t>(nomKHz / 1000),
				 guardStage == 2 ? "25 %" : "50 %", t, ecLast, gc + off - rel + 1, guardEcLine() + off - rel + 1);
	}
	setProperty("throttle", txt);
	setProperty("plimit-now", static_cast<unsigned long long>(plimitNow), 32);
	setProperty("plimit-mhz", static_cast<unsigned long long>(mhz), 32);
	setProperty("plimit-target", static_cast<unsigned long long>(plimitHotC), 32);
	setProperty("throttle-sec", static_cast<unsigned long long>(throttleSec), 32);
	setProperty("throttle-events", static_cast<unsigned long long>(throttleEvents), 32);
}

// 1.5.19: cool mode on (70 - 100) or off (0). Only the four thresholds change; the timer's next tick works with them.
// The values are the ones boot-arg smc5920g-cool=N always gave: P-state limit from N (back at N - 8), fan floor from
// N - 8, clock modulation from N + 8.
void SMC5920G::applyCool(uint32_t cool) {
	if (cool) {
		guardCool = cool;
		plimitHotC = cool;
		plimitCoolC = cool - 3;                    // 1.5.23: the stepping controller's band; 1.5.30: 3 (was 6)
		guardFanC = cool - 4;                      // 1.5.32: was cool - 8; cool mode 75 held the fan at level 4 (about
		guardC = cool + 8;                         // 4,150 rpm) at idle, the floor flapping every 30 s at 69 - 72 C
		if (guardFanC > baseGuardFanC) guardFanC = baseGuardFanC;   // 1.5.33: cool mode can only be cooler than
		if (guardC > baseGuardC) guardC = baseGuardC;               // the plist (installer cool 88 had fan 84, guard 96)
	} else {
		guardCool = 0;
		plimitHotC = baseHotC;
		plimitCoolC = baseCoolC;
		guardC = baseGuardC;
		guardFanC = baseGuardFanC;
		if (tj90 && guardC > 86) {                 // as lateInit does without cool mode: stay below the EC's 90 C cut
			guardC = 86;
			guardFanC = 76;
		}
	}
}

// 1.5.18 thermal guard (see the header). Runs every second on the timer work loop, after the core / EC temperatures of
// this tick are in. The MSR itself is written in readCoreTemp (next rendezvous, at most 1 s later).
// 1.5.43 / 1.5.44b: true when the caller logs its full line: the first change of kind k in a 60 s window (it opens the
// window; qlSeen bit k = window open) or force (always in full, not counted). Any other change is counted for quietFlush.
bool SMC5920G::quietFirst(uint32_t k, const char *now, bool force) {
	snprintf(qlNow[k], sizeof(qlNow[k]), "%s", now);
	if (!(qlSeen & (1U << k))) {
		qlSeen |= 1U << k;
		qlWin[k] = ticks;
		return true;
	}
	if (force)
		return true;
	qlN[k]++;
	return false;
}

// 1.5.43 / 1.5.44b: every tick; a window closes 60 s after it opened, with one summary line when it counted changes
void SMC5920G::quietFlush() {
	for (uint32_t k = 0; k < 4; k++) {
		if (!(qlSeen & (1U << k)) || ticks - qlWin[k] < 60)
			continue;
		if (qlN[k])
			IOLog(LOGP "thermal guard: %u more %s change(s) in the last 60 s, now %s\n", qlN[k],
				  k == 0 ? "modulation" : k == 1 ? "fan floor" : k == 2 ? "speed limit" : "platform plugin", qlNow[k]);
		qlN[k] = 0;
		qlSeen &= ~(1U << k);
	}
}

void SMC5920G::thermalGuard() {
	if (!guardOn)
		return;
#ifdef SMC5920G_LEO
	static constexpr uint32_t GuardDwellS = 10;   // 1.5.44 (e): a stage is held at least 10 s on 10.5
#else
	static constexpr uint32_t GuardDwellS = 5;    // 1.5.44 (b)
#endif
	guardLvlOn = guardLvl;                         // 1.5.48: the last tick's level, written by this tick's rendezvous
	int32_t t = cpuDie;                            // 1.5.38: the cores decide; t is the hottest core
	if (ecHistWake != wakes) {                     // 1.5.34: no reads from before a sleep in the median
		ecHistWake = wakes;
		ecHistN = 0;
		ecFace = false;
		riseN = 0;                                 // 1.5.37: nor in the rise median
		guardPrevT = 0;
		ecRiseN = 0;                               // review: nor in the EC's
		ecPrev = 0;
		guardCoolN = 0;
	}
	bool coreOk = t >= 30 && t <= 125;
	int32_t fanT = t;                              // the fan floor's sensor: the hotter of the cores and the EC
	if (cpuProx >= 30 && cpuProx <= 125) {         // EC CTMP: what the EC's own power cut looks at
		int32_t hardC = static_cast<int32_t>(baseGuardC);
		if (tj90 && hardC > 86)
			hardC = 86;
		// 1.5.34: median of the last 3 reads, so one spiky read neither engages nor releases anything
		ecHist[ecHistN % 3] = cpuProx;
		ecHistN++;
		int32_t ec = cpuProx;
		if (ecHistN >= 3) {
			int32_t a = ecHist[0], b = ecHist[1], c = ecHist[2];
			int32_t lo = a < b ? a : b, hi = a < b ? b : a;
			ec = c < lo ? lo : c > hi ? hi : c;
		}
		ecLast = ec;                               // 1.5.38: a bad read (out of 30 - 125) keeps the last median
		// 1.5.28 / 1.5.34: for the fan floor it reads 11 - 15 C above the cores; at face value only near the EC's cut
		int32_t faceC = hardC - (tj90 ? 0 : 6);
		if (ec >= faceC)
			ecFace = true;
		else if (ec + 3 < faceC)
			ecFace = false;
		int32_t e = ecFace ? ec : ec - EC_BIAS;
		if (e > fanT)
			fanT = e;
	}
	// 1.5.44 (a): no forecast for 3 s after the guard itself let the clock go faster; those rises are kept as 0
	bool blank = ticks <= riseBlankTo;
	// review: the EC median's own rise per second (median of the last 3), for the backstop's forecast
	int32_t re = ecPrev >= 30 && ecLast > ecPrev ? ecLast - ecPrev : 0;
	if (re > 6 || blank)
		re = blank ? 0 : 6;
	ecPrev = ecLast;
	ecRiseHist[ecRiseN % 3] = re;
	ecRiseN++;
	int32_t rme = 0;
	if (ecRiseN >= 3) {
		int32_t a = ecRiseHist[0], b = ecRiseHist[1], c = ecRiseHist[2];
		int32_t lo = a < b ? a : b, hi = a < b ? b : a;
		rme = c < lo ? lo : c > hi ? hi : c;
	}
	coreBadN = coreOk ? 0 : coreBadN < 1000 ? coreBadN + 1 : coreBadN;
	// 1.5.31 / 1.5.37: going up the guard acts on now + 2 x the rise per second (median of the last 3 rises, one spiky
	// read gives 0, 5, 0 -> 0). 1.5.38: on the cores, and never below 88 C (GuardRiseC is taken from 88 up)
	int32_t r = coreOk && guardPrevT >= 30 && t > guardPrevT ? t - guardPrevT : 0;
	if (r > 6)
		r = 6;                                     // a jump that large is a bad read, not heat
	if (blank)
		r = 0;                                     // 1.5.44 (a): the un-throttle's own jump
	guardPrevT = coreOk ? t : 0;
	riseHist[riseN % 3] = r;
	riseN++;
	int32_t rm = 0;
	if (riseN >= 3) {
		int32_t a = riseHist[0], b = riseHist[1], c = riseHist[2];
		int32_t lo = a < b ? a : b, hi = a < b ? b : a;
		rm = c < lo ? lo : c > hi ? hi : c;
	}
	guardRise = coreOk && t >= static_cast<int32_t>(guardRiseC) ? rm : 0;
	int32_t tp = t + 2 * guardRise;
	int32_t gc = static_cast<int32_t>(guardC), ecL = guardEcLine(), rel = static_cast<int32_t>(guardRelC);
	int32_t ecP = !blank && ecLast >= ecL - 7 ? ecLast + 2 * rme : ecLast;   // review: the backstop's forecast
	// published guard temperature: the cores, or the EC while the backstop is the nearer line (a bad core read keeps it)
	if (ecLast >= ecL - rel && (!coreOk || ecLast - ecL > tp - gc))
		guardTemp = ecLast;
	else if (coreOk)
		guardTemp = t;
	bool pub = (ticks % 10) == 0;
	if (guardTemp > guardPeak) {
		guardPeak = guardTemp;
		pub = true;
	}
	// 1.5.44b: every fan floor change is published (fanFloorUpdate) at once; 1.5.45: and logged in full only when the
	// floor in force changes (no line while nothing is written: no fan control, EC not ready, a level 4 already there)
	uint32_t flWas = fanFloorPubL == 0xFF ? 0 : fanFloorPubL;   // 0xFF: not published yet, i.e. none in force
	if (!guardFan && fanT >= static_cast<int32_t>(guardFanC)) {
		guardFan = true;
		fanFloorUpdate();
		if (fanFloorPubL != flWas && quietFirst(1, "level 4", true))
			IOLog(LOGP "thermal guard: fan floor taken, level 4 (%d C)\n", fanT);
		guardFanDue = true;                        // 1.5.43: this tick, not at the next fan poll; 1.5.46: after the clock
		pub = true;
	}
	// 1.5.37: on the cores, modulation only once the P-state limit is on its last rung (or there is none to use: no
	// platform plugin, or its calls fail), or 2 C past GuardC. 1.5.37b: not on a TJ90 EC (cut at 90 C): no room there.
	bool pl = plimitOn && platPlugin && plimitFails == 0;
#ifdef SMC5920G_LEO
	pl = pl && plimitExt;                          // the limit is PLimitSync-Leopard's: only when it is loaded
#endif
	bool may = !pl || tj90 || plimitWant >= plimitTop || tp >= gc + 2;
#ifdef SMC5920G_LEO
	if (t >= gc)                                   // PLimitSync-Leopard has its own band: at GuardC on the cores, do
		may = true;                                // not wait for its last rung
#endif
	// 1.5.38: the stage each input asks for (cores: GuardC / + 2; EC backstop: GuardEcC / + 2), one step up at a time
	// and at least GuardStepS after the last change; one step back after GuardRelN samples in a row GuardRelC under
	// the stage's lines (both of them)
	// 1.5.44 (c): on the absolute lines only (t, ecLast); the forecasts (tp, ecP) only take the fan floor early
	uint32_t wantC = coreOk && may ? (t >= gc + 2 ? 2 : t >= gc ? 1 : 0) : 0;
	// review: the backstop waits for the ladder's last rung (the EC climbs it from GuardEcC - 3) unless the EC is at
	// GuardEcC + 2 or rising; not on a TJ90 EC, nor in the Leopard build (PLimitSync-Leopard does not see the EC)
	bool mayE = !pl || tj90 || plimitWant >= plimitTop || ecLast >= ecL + 2 || ecP > ecLast;
#ifdef SMC5920G_LEO
	mayE = true;
#endif
	uint32_t wantE = !mayE || ecLast < 30 ? 0 : ecLast >= ecL + 2 ? 2 : ecLast >= ecL ? 1 : 0;
	uint32_t want = wantC > wantE ? wantC : wantE;
	// 1.5.43 fan first: the fan floor (level 4, the EC's top level) before any clock step and while one is active.
	// 1.5.46: the floor is only marked here (guardFanDue); plimitSync follows, and fanControl runs after it. The stage
	// reaches the MSR on the next tick (1.5.48: as in 1.5.45).
	bool plHot = pl && coreOk && (t >= static_cast<int32_t>(plimitHotC) || (ecLast >= 30 && ecLast >= ecL - 3));
	bool clk = want || guardStage || plimitWant || plHot;
	// 1.5.44 (c): a forecast at a modulation line takes the fan floor (fan first), never the clock
	bool fc = (coreOk && tp >= gc) || (ecLast >= 30 && ecP >= ecL);
	// 1.5.44 (d): the floor stays at least 60 s after the last tick anything needed it
	if (clk || fc || fanT >= static_cast<int32_t>(guardFanC))
		guardFanNeedAt = ticks;
	clk = clk || fc;
	if (!guardFan && clk) {
		guardFan = true;
		flWas = fanFloorPubL == 0xFF ? 0 : fanFloorPubL;
		fanFloorUpdate();
		char eb[12];
		if (fanFloorPubL != flWas && quietFirst(1, "level 4", true))
			IOLog(LOGP "thermal guard: fan floor taken, level 4, with the clock slowed (cores %d C, sensor %s)\n",
				  t, ecTxt(eb, sizeof(eb), ecLast));
		guardFanDue = true;                        // 1.5.46 (a): FANL after this tick's clock steps (timerFired)
		pub = true;
	} else if (guardFan && !clk && fanT + 8 <= static_cast<int32_t>(guardFanC) && ticks - guardFanNeedAt >= 60) {
		// 1.5.32: 8 C under again; 1.5.44 (d): and 60 s since it was last needed
		guardFan = false;
		flWas = fanFloorPubL == 0xFF ? 0 : fanFloorPubL;
		fanFloorUpdate();                          // the fan itself is handed back at the next fan poll, as before
		char eb[12];
		if (fanFloorPubL != flWas && quietFirst(1, "off", true))
			IOLog(LOGP "thermal guard: fan floor released (cores %d C, sensor %s)\n", t, ecTxt(eb, sizeof(eb), ecLast));
		pub = true;
	}
	// 1.5.48: 1.5.45's stages again (1.5.46's finer levels and slower release ran hotter than 1.5.45 in the reviews'
	// scenarios): stage 1 = 50 %, stage 2 = 25 %. guardLvl is the duty level for guard-duty and the texts (4, 5).
	uint32_t st = guardStage;
	if (want > st) {
		guardCoolN = 0;
		if (wantE > st)
			st = wantE;                            // review: the EC backstop at once; GuardStepS paces the cores only
		else if (ticks - guardChgAt >= guardStepS)
			st++;
	} else if (st) {
		int32_t off = st == 2 ? 2 : 0;
		if (!coreOk && coreBadN <= 10) {
			// review: a bad core read neither counts toward a release nor starts the count over
		} else if ((!coreOk || tp <= gc + off - rel) && ecLast <= ecL + off - rel) {
			// 1.5.44 (b) / (e): and at least GuardDwellS (5 s; 10 s on 10.5) since the last stage change
			if (++guardCoolN >= guardRelN && ticks - guardChgAt >= GuardDwellS) {
				guardCoolN = 0;
				st--;
			}
		} else {
			guardCoolN = 0;                        // at or over a release line: hold the stage, do not count
		}
	}
	if (st)
		guardSecs++;
	if (st != guardStage) {
		uint32_t was = guardLvl > 5 ? 5 : guardLvl, nl = st == 2 ? 5 : st ? 4 : 0;
		if (st > guardStage)
			guardEvents++;
		else
			riseBlankTo = ticks + 4;               // 1.5.44 (a): the MSR changes next tick, then 3 s
		guardChgAt = ticks;
		// 1.5.43: the first change in a minute in full, then one summary (quietFlush); 1.5.44b: an entry always in full;
		// 1.5.46 (e2): modulation on and off always in full too
		char now[32], eb[12];
		snprintf(now, sizeof(now), "%s duty%s", GuardPct[nl], nl ? "" : " (modulation off)");
		const char *why = st < guardStage ? (st ? "cooled" : "modulation off, cooled") : wantE > wantC ?
			(guardStage ? "sensor backstop" : "modulation on, sensor backstop") : guardStage ? "cores" : "modulation on, cores";
		if (quietFirst(0, now, !st || !guardStage || st > guardStage))
			IOLog(LOGP "thermal guard: stage %u -> %u, clock %s -> %s duty (%s; cores %d C, sensor %s, rising %d C/s)\n",
				  guardStage, st, GuardPct[was], GuardPct[nl], why, t, ecTxt(eb, sizeof(eb), ecLast), guardRise);
		guardLvl = nl;
		guardStage = st;
		pub = true;
	}
	uint32_t lv = guardLvl > 5 ? 5 : guardLvl;
	odcmWant = hasOdcm && lv ? 0x10U | (static_cast<uint32_t>(GuardDutyE[lv]) << 1) : 0U;   // bit 4 enable, bits 3:1 duty
	uint32_t seen = odcmSeen[0] | (odcmSeen[1] << 8);   // read back in this tick's rendezvous (the duty in force)
	if (seen != odcmPub) {
		odcmPub = seen;
		setProperty("guard-odcm", static_cast<unsigned long long>(seen), 32);
	}
	speedPublish();
	if (!pub)
		return;
	char txt[208];
	snprintf(txt, sizeof(txt), "%s%s%s%s: cores %d C, sensor %d C, peak %d C; fan floor %s; modulation from %d C%s",
			 st ? "THROTTLING (" : "watching", st ? GuardPct[lv] : "", st ? ")" : "", "", t, ecLast, guardPeak,
			 fanFloorTxt[0] ? fanFloorTxt : "none", gc, guardCool ? " (cool mode)" : "");   // 1.5.44b: = fan-floor
	setProperty("thermal-guard", txt);
	setProperty("guard-temp", static_cast<unsigned long long>(static_cast<uint32_t>(guardTemp)), 32);
	setProperty("guard-peak", static_cast<unsigned long long>(static_cast<uint32_t>(guardPeak)), 32);
	setProperty("guard-events", static_cast<unsigned long long>(guardEvents), 32);
	setProperty("guard-seconds", static_cast<unsigned long long>(guardSecs), 32);
}

// 1.5.26: the fastest the processor may run now (P-state limit x modulation duty) and when it is let go again, for the
// menu bar app's notice and the pane. Published only when something in it changed.
void SMC5920G::speedPublish() {
	uint32_t full = nomKHz ? static_cast<uint32_t>(nomKHz / 1000) : (pstN ? pstMHz[0] : 0);
	uint32_t lim = plimitNow != 0xFF ? plimitNow : plimitWant;
	uint32_t cap = lim && lim < pstN ? pstMHz[lim] : 0;
	if (cap > full && full)
		cap = full;
	uint32_t lv = guardLvlOn < 6 ? guardLvlOn : 5, stOn = lv == 5 ? 2 : lv ? 1 : 0;   // 1.5.48: the duty in force
	if (lv) {
		uint32_t base = cap ? cap : full;
		cap = base * GuardDutyE[lv] / 8;           // 1.5.46: the duty level in force (was 50 or 25 %)
	}
	if (cap && full && cap + 20 >= full)
		cap = 0;                                   // only the IDA step is off: that is full speed
	int32_t gc = static_cast<int32_t>(guardC);     // 1.5.37: the modulation starts at GuardC, plugin or not
	uint32_t key = cap ^ (stOn << 16) ^ (lv << 18) ^ (plimitCoolC << 20) ^ (static_cast<uint32_t>(gc) << 26) ^ (full << 3);
	if (key == speedPub)
		return;
	speedPub = key;
	setProperty("guard-stage", static_cast<unsigned long long>(stOn), 32);   // 1.5.48: with guard-odcm, in force
	setProperty("guard-duty", static_cast<unsigned long long>(lv ? GuardDutyE[lv] * 125U : 1000U), 32);   // 1.5.46
	setProperty("speed-cap-mhz", static_cast<unsigned long long>(cap), 32);
	setProperty("speed-full-mhz", static_cast<unsigned long long>(full), 32);
	setProperty("speedup-core-c", static_cast<unsigned long long>(plimitCoolC), 32);
	setProperty("speedup-sensor-c", static_cast<unsigned long long>(static_cast<uint32_t>(guardEcLine() - static_cast<int32_t>(guardRelC))), 32);   // 1.5.38: the backstop's
}

// 1.3.2: per-second CPU telemetry. Called on the timer work loop right after the per-core MSR rendezvous.
void SMC5920G::perfSample() {
	uint64_t ns = 0;
	absolutetime_to_nanoseconds(mach_absolute_time(), &ns);
	if (hasAperf) {
		uint64_t dNs = ns - lastNs;
		// 0.1 s .. 60 s: a longer gap (sleep, stalled timer) only resynchronises, so no product below can overflow
		if (prevValid && dNs >= 100000000ULL && dNs <= 60000000000ULL) {
			uint64_t full = dNs * nomKHz / 1000000ULL;   // MPERF ticks of one fully busy core over dNs
			for (size_t i = 0; i < MaxCpu; i++) {
				uint64_t t = tscNow[i], m = mperfNow[i], a = aperfNow[i];
				if (t < prevTsc[i] || m < prevMperf[i] || a < prevAperf[i]) {   // counters reset (wake)
					busyPm[i] = 0;
					effMHz[i] = 0;
					continue;
				}
				uint64_t dT = t - prevTsc[i], dM = m - prevMperf[i], dA = a - prevAperf[i];
				uint64_t b = full ? dM * 1000ULL / full : 0;
				busyPm[i] = b > 1000 ? 1000 : static_cast<uint32_t>(b);
				uint64_t f = dM ? nomKHz * dA / dM / 1000ULL : 0;
				effMHz[i] = f > 10000 ? 0 : static_cast<uint32_t>(f);
				if (i == 0)
					tscKHz = static_cast<uint32_t>(dT * 1000000ULL / dNs);
			}
		}
		for (size_t i = 0; i < MaxCpu; i++) {
			prevTsc[i] = tscNow[i];
			prevMperf[i] = mperfNow[i];
			prevAperf[i] = aperfNow[i];
		}
		prevValid = true;
		lastNs = ns;
	}
	bool tcc = false, hot = false;
	for (size_t i = 0; i < MaxCpu; i++) {
		if (coreRaw[i] & 0x1) tcc = true;
		if (coreRaw[i] & 0x4) hot = true;
	}
	if (tcc) tccSec++;
	if (hot) prochotSec++;

	// Property names as inline char arrays (no pointer tables: clang turns those into relative lookup tables,
	// SUBTRACTOR relocations that kxld cannot process).
	static const char ratioKey[MaxCpu][16] = {"cpu0-ratio-x10", "cpu1-ratio-x10"};
	static const char busyKey[MaxCpu][16] = {"cpu0-busy", "cpu1-busy"};
	static const char mhzKey[MaxCpu][16] = {"cpu0-mhz", "cpu1-mhz"};
	static const char ctlKey[MaxCpu][16] = {"cpu0-perf-ctl", "cpu1-perf-ctl"};
	static const char idaKey[MaxCpu][16] = {"cpu0-ida-sec", "cpu1-ida-sec"};
	static const char maxKey[MaxCpu][16] = {"cpu0-mhz-max", "cpu1-mhz-max"};
	for (size_t i = 0; i < MaxCpu; i++) {
		uint32_t ps = perfRaw[i];
		pubNum(6 + i, ratioKey[i], ((ps >> 8) & 0x1F) * 10 + ((ps & 0x4000) ? 5 : 0), 32);
		// 1.4.0: Intel Dynamic Acceleration seen = APERF ran faster than MPERF over the second (architectural: a ratio
		// above 1 means IDA, Intel SDM 14.2); without APERF/MPERF, the current ratio above IA32_PLATFORM_ID's maximum
		uint32_t r2 = ((ps >> 8) & 0x1F) * 2 + ((ps >> 14) & 1);
		bool ida = hasAperf ? effMHz[i] > nomKHz / 1000 + 40 : r2 > hfmRatio2;
		if (ida)
			idaSec[i]++;
		if (hasAperf && effMHz[i] > mhzMax[i])
			mhzMax[i] = effMHz[i];
		pubNum(0 + i, ctlKey[i], ctlRaw[i], 64);       // 1.5.39: on change only
		pubNum(2 + i, idaKey[i], idaSec[i], 32);
		if (hasAperf) {
			setProperty(busyKey[i], static_cast<unsigned long long>(busyPm[i]), 32);
			setProperty(mhzKey[i], static_cast<unsigned long long>(effMHz[i]), 32);
			pubNum(4 + i, maxKey[i], mhzMax[i], 32);
		}
	}
	uint32_t ps = perfRaw[0];
	setProperty("cpu-perf-status", const_cast<uint32_t *>(perfRaw), sizeof(perfRaw));
	pubNum(8, "cpu-ratio-x10", ((ps >> 8) & 0x1F) * 10 + ((ps & 0x4000) ? 5 : 0), 32);
	pubNum(9, "cpu-vid", ps & 0xFF, 32);
	uint32_t ct[MaxCpu] = {static_cast<uint32_t>(coreTemp[0]), static_cast<uint32_t>(coreTemp[1])};
	setProperty("cpu-temps", ct, sizeof(ct));
	if (!(pubValid & (1U << 24)) || memcmp(thermPub, const_cast<uint32_t *>(coreRaw), sizeof(thermPub)) != 0) {
		memcpy(thermPub, const_cast<uint32_t *>(coreRaw), sizeof(thermPub));
		pubValid |= 1U << 24;
		setProperty("cpu-therm-status", thermPub, sizeof(thermPub));
	}
	pubNum(10, "cpu-tcc-sec", tccSec, 32);
	pubNum(11, "cpu-prochot-sec", prochotSec, 32);
	if (hasAperf)
		setProperty("cpu-tsc-khz", static_cast<unsigned long long>(tscKHz), 32);
}

// 1.3.2: G86 clocks, decoded exactly as nouveau nvkm/subdev/clk/nv50.c (Linux 6.6) for chipset 0x84/0x86.
// Every value in kHz. Only register reads.
uint32_t SMC5920G::gpuCrystal() const {
	switch (gr(0x101000) & 0x00400040) {
		case 0x00000000: return 13500;
		case 0x00000040: return 14318;
		case 0x00400000: return 27000;
		default:         return 25000;
	}
}

// sel: the c040 bit that switches this PLL's reference to href (nouveau read_pll_ref): 0x4028 -> 0x00200000,
// 0x4020 -> 0x00400000, 0x4008 -> 0x00010000. Passed by the caller (no switch on the base, no lookup table).
uint32_t SMC5920G::gpuPllRef(uint32_t sel) const {
	if (gr(0xc040) & sel)
		return 100000;                             // href: PCIe reference clock
	uint32_t coef = gr(0xe81c);                    // read_pll_src, chipset 0x84/0x86/0x92
	uint32_t P = (coef >> 16) & 7, N = (coef >> 8) & 0xFF, M = coef & 0xFF;
	return M ? static_cast<uint32_t>((static_cast<uint64_t>(gpuCrystal()) * N / M) >> P) : 0;
}

uint32_t SMC5920G::gpuDom6() const {
	uint32_t mast = gr(0xc040), P = gr(0x4700) & 7;
	switch (mast & 0x0c000000) {
		case 0x00000000: return 100000;
		case 0x08000000: return 277780;            // hclk = href * 27778 / 10000
		case 0x0c000000: return (277780 * 3) >> P;
		default:         return 0;
	}
}

uint32_t SMC5920G::gpuReadPll(uint32_t base, uint32_t sel) const {
	uint32_t mast = gr(0xc040), ctrl = gr(base), coef = gr(base + 4);
	if (base == 0x4028 && (mast & 0x00100000))
		return gpuDom6();
	uint64_t ref = gpuPllRef(sel), freq = 0;
	uint32_t N2 = coef >> 24, M2 = (coef >> 16) & 0xFF, N1 = (coef >> 8) & 0xFF, M1 = coef & 0xFF;
	if ((ctrl & 0x80000000) && M1) {
		freq = ref * N1 / M1;
		if ((ctrl & 0x40000100) == 0x40000000)
			freq = M2 ? freq * N2 / M2 : 0;
	}
	return static_cast<uint32_t>(freq);
}

void SMC5920G::gpuClocks() {
	if (!gpuMmio)
		return;
	static const uint32_t regs[GpuClkRegs] = {0x101000, 0xc040, 0xe81c, 0x4008, 0x400c, 0x4020, 0x4024, 0x4028, 0x402c, 0x4030, 0x4034, 0x4700};
	for (size_t i = 0; i < GpuClkRegs; i++)
		gpuClkRaw[i] = gr(regs[i]);
	uint32_t mast = gpuClkRaw[1], P;
	// core
	P = (mast & 0x00100000) ? 0 : (gr(0x4028) >> 16) & 7;
	switch (mast & 3) {
		case 0: gpuClk[0] = gpuCrystal() >> P; break;
		case 1: gpuClk[0] = gpuDom6(); break;
		case 2: gpuClk[0] = gpuReadPll(0x4020, 0x00400000) >> P; break;
		default: gpuClk[0] = gpuReadPll(0x4028, 0x00200000) >> P; break;
	}
	// shader
	P = (gr(0x4020) >> 16) & 7;
	switch (mast & 0x30) {
		case 0x00: {
			uint32_t host = 0;
			switch (mast & 0x30000000) {
				case 0x00000000: host = 100000; break;
				case 0x10000000: host = 0; break;
				default:         host = 277780; break;
			}
			gpuClk[1] = ((mast & 0x80) ? host : gpuCrystal()) >> P;
			break;
		}
		case 0x10: gpuClk[1] = 0; break;
		case 0x20: gpuClk[1] = gpuReadPll(0x4028, 0x00200000) >> P; break;
		default:   gpuClk[1] = gpuReadPll(0x4020, 0x00400000) >> P; break;
	}
	// memory
	uint32_t m = gr(0x4008);
	P = (m >> 16) & 7;
	if (m & 0x200) {
		switch (mast & 0xc000) {
			case 0x0000: gpuClk[2] = gpuCrystal() >> P; break;
			case 0x4000: gpuClk[2] = 0; break;
			default:     gpuClk[2] = 100000 >> P; break;
		}
	} else {
		gpuClk[2] = gpuReadPll(0x4008, 0x00010000) >> P;
	}
	pubNum(13, "gpu-core-mhz", gpuClk[0] / 1000, 32);   // 1.5.39: on change only
	pubNum(14, "gpu-shader-mhz", gpuClk[1] / 1000, 32);
	pubNum(15, "gpu-mem-mhz", gpuClk[2] / 1000, 32);
	if (!(pubValid & (1U << 25)) || memcmp(clkPub, gpuClkRaw, sizeof(clkPub)) != 0) {
		memcpy(clkPub, gpuClkRaw, sizeof(clkPub));
		pubValid |= 1U << 25;
		setProperty("gpu-clk-regs", clkPub, sizeof(clkPub));
	}
}

// 1.5.40: once a tick. Per-tick numbers start over after each publish; everything is set only when it changed.
void SMC5920G::latPublish() {
	uint32_t irq = __sync_lock_test_and_set(&latIrqTick, 0U), ec = __sync_lock_test_and_set(&latEcTick, 0U);
	uint32_t sum = __sync_lock_test_and_set(&latEcSum, 0U), n = __sync_lock_test_and_set(&latEcN, 0U);
	ecRingPush(n, sum);                            // 1.5.47 (7)
	latIrqB[irq < 50 ? 0 : irq < 500 ? 1 : irq < 2000 ? 2 : 3]++;
	latEcB[sum < 2000 ? 0 : sum < 10000 ? 1 : sum < 50000 ? 2 : 3]++;
	if (sum > latSumBoot)
		latSumBoot = sum;
	if (++latTicks % 60 == 0) {                    // GPU guard asserts in the last full minute
		latGpuMin = gpuAsserts - latGpuAt;
		latGpuAt = gpuAsserts;
	}
	char txt[224];
	// the boot maxima of the first four are the numbers below (the text has to fit 224 bytes with every value at its top)
	// 1.5.44b: the GPU guard's asserts as its log line and gpu-guard-asserts give them: boot total, then the last minute
	snprintf(txt, sizeof(txt), "tick: irqoff %u us, ACPI EC calls %u, ec-us-sum %u, longest call %u; boot max: GPU fb send "
			 "%u, GPU root send %u us; gpu-guard-asserts %u (%u in the last minute)", irq, n, sum, ec, latGpuBoot,
			 latGpuRootBoot, gpuAsserts, latGpuMin);
	if (strcmp(txt, latTxt) != 0) {
		strlcpy(latTxt, txt, sizeof(latTxt));
		setProperty("irqoff-ec", txt);
	}
	if (latIrqBoot != latIrqPub) {
		latIrqPub = latIrqBoot;
		setProperty("irqoff-us-max", static_cast<unsigned long long>(latIrqPub), 32);
	}
	if (latTrcBoot != latTrcPub) {
		latTrcPub = latTrcBoot;
		setProperty("irqoff-trace-us-max", static_cast<unsigned long long>(latTrcPub), 32);
	}
	if (latEcBoot != latEcPub) {
		latEcPub = latEcBoot;
		setProperty("ec-us-max", static_cast<unsigned long long>(latEcPub), 32);
		const char *w = latEcWhat;                 // 1.5.41: which call, set only with a new maximum
		char wt[64];
		if (latEcArg != 0xFFFFFFFFU)
			snprintf(wt, sizeof(wt), "%s 0x%x at %u s", w ? w : "?", latEcArg, latEcAt);
		else
			snprintf(wt, sizeof(wt), "%s at %u s", w ? w : "?", latEcAt);
		setProperty("ec-us-max-call", wt);
	}
	if (latSumBoot != latSumPub) {
		latSumPub = latSumBoot;
		setProperty("ec-us-sum-max", static_cast<unsigned long long>(latSumPub), 32);
	}
	// buckets: when one above the lowest moved, and once a minute for the two lowest
	bool moved = latTicks % 60 == 0;
	for (uint32_t i = 0; i < 3; i++)
		moved = moved || latBPub[i] != latIrqB[i + 1] || latBPub[3 + i] != latEcB[i + 1];
	if (moved) {
		for (uint32_t i = 0; i < 3; i++) {
			latBPub[i] = latIrqB[i + 1];
			latBPub[3 + i] = latEcB[i + 1];
		}
		snprintf(txt, sizeof(txt), "%u ticks; irqoff <50 us %u, 50-500 us %u, 0.5-2 ms %u, >2 ms %u; EC sum <2 ms %u, "
				 "2-10 ms %u, 10-50 ms %u, >50 ms %u", latTicks, latIrqB[0], latIrqB[1], latIrqB[2], latIrqB[3],
				 latEcB[0], latEcB[1], latEcB[2], latEcB[3]);
		setProperty("irqoff-ec-buckets", txt);
	}
}

// 1.5.39: setProperty only when the number differs from what this cache last published (pubValid cleared at wake)
void SMC5920G::pubNum(uint32_t i, const char *key, uint64_t v, uint32_t bits) {
	if (i < 24) {
		if ((pubValid & (1U << i)) && pubCache[i] == v)
			return;
		pubCache[i] = v;
		pubValid |= 1U << i;
	}
	setProperty(key, static_cast<unsigned long long>(v), bits);
}

#ifndef SMC5920G_LEO
// 1.5.36 GPU clock guard (see the header). Runs every second on the timer work loop, after gpuClocks() and the thermal
// guard of this tick.
void SMC5920G::gpuGuardSay(const char *txt) {
	if (strncmp(gpuGuardTxt, txt, sizeof(gpuGuardTxt)) == 0)
		return;
	strlcpy(gpuGuardTxt, txt, sizeof(gpuGuardTxt));
	setProperty("gpu-guard", gpuGuardTxt);
}

static bool dataIs(OSObject *o, const char *s) {   // an OSData holding the C string s (NUL-terminated or not)
	OSData *d = OSDynamicCast(OSData, o);
	size_t n = strlen(s);
	if (!d || d->getLength() < n)
		return false;
	const char *b = static_cast<const char *>(d->getBytesNoCopy());
	return b && memcmp(b, s, n) == 0 && (d->getLength() == n || b[n] == 0);
}

// The parts that do not change while running (OS, machine, card), once; AGPM every 10 s until it is there.
bool SMC5920G::gpuGuardGate() {
	if (gpuGate == 0) {
		const char *why = nullptr;
		if (version_major < 12 || version_major > 15) {
			why = "inactive: OS X 10.8 - 10.11 only";
		} else {
			bool mbp = false;
			if (IORegistryEntry *root = IORegistryEntry::fromPath("/", gIODTPlane)) {
				mbp = dataIs(root->getProperty("model"), "MacBookPro4,1") ||
					  dataIs(root->getProperty("board-id"), "Mac-F42C89C8") ||
					  dataIs(root->getProperty("board-id"), "Mac-F42C86C8");
				root->release();
			}
			if (!mbp)
				why = "inactive: model is not MacBookPro4,1";
		}
		if (!why) {
			if (OSDictionary *m = serviceMatching("IOPCIDevice")) {
				OSIterator *it = getMatchingServices(m);
				m->release();
				if (it) {
					while (OSObject *o = it->getNextObject()) {
						IOService *pci = OSDynamicCast(IOService, o);
						OSData *ven = pci ? OSDynamicCast(OSData, pci->getProperty("vendor-id")) : nullptr;
						OSData *dev = pci ? OSDynamicCast(OSData, pci->getProperty("device-id")) : nullptr;
						if (!ven || !dev || ven->getLength() < 2 || dev->getLength() < 2)
							continue;
						uint16_t v = *static_cast<const uint16_t *>(ven->getBytesNoCopy());
						uint16_t d = *static_cast<const uint16_t *>(dev->getBytesNoCopy());
						if (v == 0x10DE && (d == 0x0407 || d == 0x0425)) {
							gpuPci = pci;
							gpuPci->retain();
							break;
						}
					}
					it->release();
				}
			}
			if (!gpuPci)
				why = "inactive: no GeForce 8600M GS / 8400M GS (10de:0407 / 0425)";
		}
		gpuGate = why ? 2 : 1;
		if (why) {
			gpuGuardSay(why);
			return false;
		}
	}
	if (gpuGate != 1)
		return false;
	if (!gpuAgpm && (gpuAgpmAt == 0 || ticks - gpuAgpmAt >= 10)) {
		gpuAgpmAt = ticks ? ticks : 1;
		gpuAgpm = anyService(serviceMatching("AGPMController")) || anyService(nameMatching("gpu-control"));
		if (gpuAgpm)
			IOLog(LOGP "GPU guard: AGPM is running, guard active\n");
	}
	if (!gpuAgpm) {
		gpuGuardSay("inactive: AGPM is not running (no AGPMController)");
		return false;
	}
	return true;
}

// GPU busy % from the accelerator's PerformanceStatistics ("GPU Core Utilization", 1e7 = 1 %), the busiest one; -1: none.
int32_t SMC5920G::gpuBusyPct() {
	int32_t best = -1;
	OSDictionary *m = serviceMatching("IOAccelerator");
	if (!m)
		return -1;
	OSIterator *it = getMatchingServices(m);
	m->release();
	if (!it)
		return -1;
	while (OSObject *o = it->getNextObject()) {
		IOService *acc = OSDynamicCast(IOService, o);
		OSObject *p = acc ? acc->copyProperty("PerformanceStatistics") : nullptr;
		if (OSDictionary *d = OSDynamicCast(OSDictionary, p))
			if (OSNumber *u = OSDynamicCast(OSNumber, d->getObject("GPU Core Utilization"))) {
				uint64_t v = (u->unsigned64BitValue() + 5000000ULL) / 10000000ULL;
				int32_t pct = v > 100 ? 100 : static_cast<int32_t>(v);
				if (pct > best)
					best = pct;
			}
		if (p)
			p->release();
	}
	it->release();
	return best;
}

// AGPM's own path: the state straight to the GeForce's framebuffers (on the PCI device or one nub below it).
// With send false it only counts them (on the gate); the send itself runs from gpuFbCall, never under the gate, so a
// framebuffer override that waits on NVDA's sleep work cannot hold willSleep's runAction.
uint32_t SMC5920G::gpuFbAggr(uint32_t state, bool send) {
	uint32_t n = 0;
	OSDictionary *m = serviceMatching("IOFramebuffer");
	if (!m)
		return 0;
	OSIterator *it = getMatchingServices(m);
	m->release();
	if (!it)
		return 0;
	while (OSObject *o = it->getNextObject()) {
		IOService *fb = OSDynamicCast(IOService, o);
		IOService *up = fb ? fb->getProvider() : nullptr;
		if (!up || (up != gpuPci && up->getProvider() != gpuPci))
			continue;
		if (send) {
			uint64_t t0 = latNow();
			fb->setAggressiveness(GpuAggr, state);
			latMax(latGpuBoot, latUs(t0));         // 1.5.40: the framebuffer send (a GPU reclock), off the gate
		}
		if (++n >= 4)
			break;
	}
	it->release();
	return n;
}

void SMC5920G::gpuGuard() {
	if (!gpuGuardOn || ticks < LateTicks)
		return;
	if (!gpuGuardGate()) {
		gpuFresh = true;
		return;
	}
	if (!gpuMmio || !gpuClk[0]) {
		gpuGuardSay("waiting: GPU core clock not readable");
		gpuFresh = true;
		return;
	}
	if (woke && wakeAge < 27) {                   // the first tick is 3 s after HasPoweredOn: 30 s after the wake
		gpuGuardSay("paused: 30 s after a wake");
		gpuFresh = true;
		return;
	}
	int32_t busy = gpuBusyPct();
	if (busy < 0) {
		gpuGuardSay("waiting: no GPU Core Utilization from the accelerator");
		gpuFresh = true;
		return;
	}
	if (gpuPubBusy != static_cast<uint32_t>(busy)) {
		gpuPubBusy = static_cast<uint32_t>(busy);
		setProperty("gpu-busy-pct", static_cast<unsigned long long>(busy), 32);
	}
	// AGPM's MacBookPro5,1 GFX0 bands on idle % (see the header)
	static const uint8_t hi[4] = {57, 65, 82, 100}, lo[4] = {0, 68, 75, 95};
	static const uint32_t mhz[4] = {450, 275, 168, 168};
	uint32_t idle = 100 - static_cast<uint32_t>(busy), s = gpuBand;
	if (gpuFresh) {                                // first sample (start, wake, after a pause): straight to its band
		s = 0;
		while (s < 3 && idle > hi[s])
			s++;
		gpuSlowTicks = 0;
		gpuFresh = false;
	} else if (s > 0 && idle < lo[s] && idle <= hi[s - 1]) {
		while (s > 0 && idle < lo[s] && idle <= hi[s - 1])
			s--;
		gpuSlowTicks = 0;
	} else if (s < 3 && idle > hi[s] + 5) {      // 5 points of hysteresis on the slower side (62 / 70 / 87)
		if (++gpuSlowTicks >= 3) {
			s++;
			gpuSlowTicks = 0;
		}
	} else {
		gpuSlowTicks = 0;
	}
	gpuBand = s;
	bool hot = gpuTemp >= 90 || guardStage || guardFan || plimitWant;
	uint32_t target = hot && s == 0 ? 1 : s;
	if (gpuPubTarget != target) {
		gpuPubTarget = target;
		setProperty("gpu-guard-target", static_cast<unsigned long long>(target), 32);
	}
	uint32_t clk = gpuClk[0] / 1000, want = mhz[target];
	uint32_t diff = clk > want ? clk - want : want - clk;
	char txt[96];
	if (diff * 100 <= want * 15) {
		snprintf(txt, sizeof(txt), "on: state %u (%u MHz)%s", target, want, hot && s == 0 ? ", held from 0: hot" : "");
		gpuGuardSay(txt);
		return;
	}
	if (clk < want && s < 3 && idle > hi[s] + 5) { // the band is following the card down: never push it back up
		snprintf(txt, sizeof(txt), "on: state %u (%u MHz), card ahead going down (%u MHz)", target, want, clk);
		gpuGuardSay(txt);
		return;
	}
	if (!gpuWs) {
		IOService *res = getResourceService();
		OSObject *w = res ? res->copyProperty("WindowServer") : nullptr;
		if (w) {
			gpuWs = true;
			w->release();
		}
	}
	if (!gpuWs) {
		gpuGuardSay("waiting: no WindowServer yet");
		return;
	}
	if (gpuAssertAt && ticks - gpuAssertAt < 2)
		return;
	if (gpuMinAt == 0 || ticks - gpuMinAt >= 60) {
		gpuMinAt = ticks;
		gpuMinN = 0;
	}
	if (gpuMinN >= 10) {
		snprintf(txt, sizeof(txt), "contested: state %u wanted, %u MHz; 10 re-asserts this minute", target, clk);
		gpuGuardSay(txt);
		return;
	}
	// The root domain keeps one record per type and passes a request on only when it changes that record, so a state
	// equal to its record (the plugin's last one, while AGPM moved the card) goes to the framebuffers directly.
	IOPMrootDomain *rd = getPMRootDomain();
	unsigned long rec = 0xFFFF;
	bool viaRoot = rd && (static_cast<IOService *>(rd)->getAggressiveness(GpuAggr, &rec) != kIOReturnSuccess || rec != target);
	uint32_t fbs = 0;
	if (viaRoot) {
		uint64_t t0 = latNow();
		static_cast<IOService *>(rd)->setAggressiveness(GpuAggr, target);
		latMax(latGpuRootBoot, latUs(t0));         // 1.5.40: the usual path; returns before the driver reclocks
	}
	else if ((fbs = gpuFbAggr(target, false)) && gpuFbCall) {
		gpuFbState = target;
		thread_call_enter(gpuFbCall);
	} else
		fbs = 0;
	if (!viaRoot && !fbs) {
		gpuGuardSay("waiting: no GeForce framebuffer to send the state to");
		return;
	}
	gpuAssertAt = ticks ? ticks : 1;
	gpuMinN++;
	gpuAsserts++;
	if (gpuPubAsserts != gpuAsserts) {
		gpuPubAsserts = gpuAsserts;
		setProperty("gpu-guard-asserts", static_cast<unsigned long long>(gpuAsserts), 32);
	}
	snprintf(txt, sizeof(txt), "on: state %u (%u MHz) re-asserted, clock was %u MHz", target, want, clk);
	gpuGuardSay(txt);
	if (!gpuLogged || ticks - gpuLogAt >= 60) {
		gpuLogged = true;
		gpuLogAt = ticks;
		IOLog(LOGP "GPU guard: busy %d %%, state %u (%u MHz) wanted%s, core clock %u MHz: re-asserted via %s; "
			  "gpu-guard-asserts %u (%u in the last minute)\n", busy, target, want, hot && s == 0 ? " (hot: not 0)" : "", clk,
			  viaRoot ? "root domain" : "framebuffer", gpuAsserts, latGpuMin);
	}
}
#endif

// 1.5.20 (26 Nov: no "ec-ram" in any ioreg since 1.5.16, so the pane's EC rows stayed empty). ACSM.ECDM first; when it
// fails or returns something shorter than 255 bytes, the same 255 bytes one ECRB call at a time (each ~0.1 - 0.4 ms under
// EC0.MUT1, so this runs once at tick 10 and then only every max(EcDumpSec, 300) s - the 10 s dump of 1.5.x delayed the
// brightness / WiFi keys). "ec-ram-source" says which way it came. 1.5.41: ECDM is no longer called (see ecSnapshot).
void SMC5920G::ecPublish() {
	OSData *o = OSData::withBytes(ecCache, sizeof(ecCache));
	if (o) {
		setProperty("ec-ram", o);
		o->release();
	}
}

// 1.5.24: every 10 s, only the EC bytes the menu bar app / pane show (power source, LED / LAN / lid bits, brightness
// level, temperatures, radio byte, battery percentage), one ECRB each, between full snapshots.
void SMC5920G::ecLive() {
	// 1.5.39: 0x51 / 0x58 / 0x59 / 0x60 as read by this tick or the one before (tickEc); a fresh ECRB only if not
	static const uint8_t live[9] = {0x51, 0x58, 0x59, 0x60, 0x40, 0x43, 0x4C, 0x54, 0x77};
	if (!ecCacheOk)
		return;
	bool changed = false;
	for (size_t i = 0; i < sizeof(live); i++) {
		uint32_t v = 0;
		bool ok;
		if (i < 4 && tickEcAt[i] && ticks + 1 - tickEcAt[i] <= 1) {
			v = tickEcV[i];
			ok = true;
		} else {
			ok = ecByte(live[i], v);
		}
		if (ok && ecCache[live[i]] != static_cast<uint8_t>(v)) {
			ecCache[live[i]] = static_cast<uint8_t>(v);
			changed = true;
		}
	}
	if (changed)
		ecPublish();
}

// 1.5.41: no ACSM.ECDM any more. ECDM reads EDMP, a 255-byte field of EC0.ERAM, in one ACPI method that holds EC0.MUT1
// for all 255 EC transactions (SSDT-SENS ECDM); its tick-10 call was the only once-per-boot EC call and the only one of
// 255 transactions, and "ec-us-max" was ~2.0 s on every 10.7 / 10.8 boot of 1.5.40 (2004819 / 2003250 us), which held the
// EC mutex (Fn keys, brightness, battery, _Qxx) that long. ECDM also never worked here: every log since 1.5.25 says
// "ECDM 0xe00002bc / 0xe00002c2, nothing 0 bytes" and the byte sweep after it read all 255 bytes ("0 unreadable").
// The snapshot is the 1.5.25 sweep now: 16 ECRB a tick, each
// its own method call, so the mutex is free between bytes. "ec-us-max-call" names the call behind "ec-us-max".
void SMC5920G::ecSnapshot() {
	if (ecFallbackLast && ticks - ecFallbackLast < (dumpEvery > 300 ? dumpEvery : 300))
		return;
	if (ecSweep < 0x100)
		return;                                    // a sweep is already running
	ecFallbackLast = ticks ? ticks : 1;
	strlcpy(ecSweepWhy, "one method call per byte, ECDM not called", sizeof(ecSweepWhy));
	ecSweepBad = 0;
	ecSweep = 0;
	ecSweepStep();
}

void SMC5920G::ecSweepStep() {
	if (ecSweep >= 0x100)
		return;
	uint32_t end = ecSweep + 16 < 255 ? ecSweep + 16 : 255;
	for (; ecSweep < end; ecSweep++) {
		uint32_t v = 0;
		if (ecByte(ecSweep, v))
			ecSweepBuf[ecSweep] = static_cast<uint8_t>(v);
		else {
			ecSweepBuf[ecSweep] = 0;
			ecSweepBad++;
		}
	}
	if (ecSweep < 255)
		return;
	ecSweep = 0x100;
	ecSweepBuf[255] = 0;
	char src[160];
	snprintf(src, sizeof(src), "ECRB 16 bytes a second (%u unreadable); %s", ecSweepBad, ecSweepWhy);
	setProperty("ec-ram-source", src);
	if (ecSweepBad < 255) {
		memcpy(ecCache, ecSweepBuf, 256);
		ecCacheOk = true;
		ecPublish();
	}
	if (!ecFallbackLogged) {
		ecFallbackLogged = true;
		IOLog(LOGP "EC RAM snapshot: %s\n", src);
	}
}

uint32_t SMC5920G::cfg(const char *key, uint32_t def) {
	OSNumber *n = OSDynamicCast(OSNumber, getProperty(key));
	return n ? n->unsigned32BitValue() : def;
}

bool SMC5920G::ecByte(uint32_t off, uint32_t &val) {
	if (!acpi || off > 0xFE || !ecReady)             // 1.5.42 gate
		return false;
	OSNumber *o = OSNumber::withNumber(static_cast<unsigned long long>(off), 32);
	if (!o)
		return false;
	OSObject *params[1] = {o};
	OSObject *res = nullptr;
	uint64_t t0 = latNow();
	IOReturn r = acpi->evaluateObject("ECRB", &res, params, 1);
	latEc(t0, "ECRB", off);                        // 1.5.40
	o->release();
	OSNumber *n = OSDynamicCast(OSNumber, res);
	bool ok = r == kIOReturnSuccess && n && n->unsigned32BitValue() <= 0xFF;
	if (ok)
		val = n->unsigned32BitValue();
	OSSafeReleaseNULL(res);
	return ok;
}

void SMC5920G::pollFan() {
	uint32_t lo = 0, hi = 0;
	if (!ecByte(fanReg, lo))
		return;
	if (fanRegHi != 0xFF && !ecByte(fanRegHi, hi))
		return;
	uint32_t raw = (hi << 8) | lo;
	uint32_t rpm = 0;
	switch (fanFormat) {
		case 1: rpm = raw; break;
		case 2: rpm = (raw && raw != 0xFFFF && raw != 0xFF) ? fanScale / raw : 0; break;
		default: rpm = raw * fanScale; break;
	}
	fanRpm = rpm;
	if (raw != fanRawLast) {
		fanRawLast = raw;
		setProperty("fan-raw", static_cast<unsigned long long>(raw), 32);
		setProperty("fan-rpm", static_cast<unsigned long long>(rpm), 32);
	}
}

// 1.4.0 FanFormat 3: RPM windows of the EC firmware's regulator, tach periods {slowest, fastest} per level, from the
// firmware tables (table A at code 0x2DDBE, table B at 0x2DDCE, 4 bytes per level, level 0 unused).
static const uint16_t FanWinA[5][2] = {{0, 0}, {0x16C, 0x153}, {0x12A, 0x119}, {0x10A, 0xFC}, {0xF0, 0xE5}};
static const uint16_t FanWinB[5][2] = {{0, 0}, {0x15F, 0x148}, {0x125, 0x115}, {0xFC, 0xF0}, {0xF3, 0xDF}};

uint32_t SMC5920G::fanWinRpm(uint32_t level, bool fast) const {
	if (level < 1 || level > 4)
		return 0;
	const uint16_t (*w)[2] = (fanMode & 2) ? FanWinB : FanWinA;
	uint32_t p = w[level][fast ? 1 : 0];
	return p ? fanScale / p : 0;
}

// Lowest level whose fastest RPM reaches the floor; 0 = no floor.
uint32_t SMC5920G::fanLevelFor(uint32_t rpm) const {
	if (rpm < fanFloorMin)
		return 0;
	for (uint32_t l = 1; l <= 4; l++)
		if (fanWinRpm(l, true) >= rpm)
			return l;
	return 4;
}

void SMC5920G::fanPublish(size_t i, const char *key, uint32_t v) {
	if (i < 8 && fanPub[i] == v)
		return;
	if (i < 8)
		fanPub[i] = v;
	setProperty(key, static_cast<unsigned long long>(v), 32);
}

bool SMC5920G::fanCall(const char *method, uint32_t arg, bool withArg, uint32_t &ret) {
	if (!acpi || !ecReady)                         // 1.5.42 gate
		return false;
	// review of 1.5.47: the sleep hand-back is FANL alone (one EC transaction, it always writes); review of 1.5.48: so
	// are the guard's floor and the hand-back (fanWriteL); the idle curve's writes go through fanWrite (FANM, ECRB, FANW)
	OSObject *res = nullptr;
	IOReturn r;
	if (withArg) {
		OSNumber *o = OSNumber::withNumber(static_cast<unsigned long long>(arg), 32);
		if (!o)
			return false;
		OSObject *params[1] = {o};
		uint64_t t0 = latNow();
		r = acpi->evaluateObject(method, &res, params, 1);
		latEc(t0, method, arg);                    // 1.5.40
		o->release();
	} else {
		uint64_t t0 = latNow();
		r = acpi->evaluateObject(method, &res);
		latEc(t0, method);
	}
	OSNumber *n = OSDynamicCast(OSNumber, res);
	bool ok = r == kIOReturnSuccess && n && n->unsigned64BitValue() <= 0xFF;   // Ones = refused (EC not ready, bad level)
	if (n)
		ret = n->unsigned32BitValue();
	OSSafeReleaseNULL(res);
	fanWrites++;
	return ok;
}

// 1.5.47 (6): one fan level write in three timed parts, so a log shows which one is slow (the owner's 10.8 boot: the
// first FANL after the firmware had the fan took exactly 2.00 s, twice, like a fixed AppleACPIEC transaction timeout):
//   1. ACSM.FANM: EC0.MUT1 taken and given back, nothing else (the wait for the EC mutex alone);
//   2. ECRB 0x5E: the level the EC holds; no write when it already is the level wanted;
//   3. ACSM.FANW: the write alone, returns the level (SSDT-SENS 0x3502). FANL (write and read back inside MUT1) on an
//      older SSDT-SENS. The read-back is ECRB 0x5E on the next tick (fanVerify), outside the write.
// A write over 100 ms is logged with its parts. inTick (fanControl, from the timer): after a part over 1 s the write in
// progress still goes on, but no later fan write in that tick (it is put off to the next tick, guardFanDue); a write
// that was refused is tried again the next tick too. Review of 1.5.48: only the idle curve comes here; the guard's
// floor and the hand-back are one FANL (fanWriteL), the sleep hand-back FANL alone (fanCall).
bool SMC5920G::fanWrite(uint32_t lv, uint32_t &ret, bool inTick) {
	if (!acpi || !ecReady || lv < 1 || lv > 4)
		return false;
	uint32_t tk = ticks ? ticks : 1;
	if (inTick && fanSlowTick == tk) {
		guardFanDue = true;                        // a fan write part took over 1 s this tick: the next tick
		return false;
	}
	uint32_t usM = 0, usR = 0, usW = 0, cur = 0xFF;
	OSObject *res = nullptr;
	uint64_t t0;
	if (fanHaveM != 2) {
		t0 = latNow();
		IOReturn r = acpi->evaluateObject("FANM", &res);
		latEc(t0, "FANM");
		usM = latUs(t0);
		OSSafeReleaseNULL(res);
		if (!fanHaveM)
			fanHaveM = r == kIOReturnSuccess ? 1 : 2;
	}
	t0 = latNow();
	bool rd = ecByte(0x5E, cur);
	usR = latUs(t0);
	bool skip = rd && cur == lv, ok = skip, wrote = false;
	bool slow = usM > 1000000 || usR > 1000000;
	const char *m = fanHaveW == 2 ? "FANL" : "FANW";
	if (skip) {
		fanHeld = cur;                             // FANS reads it again at the next poll
		ret = cur;
		fanSkipN++;
	} else {                                       // review of 1.5.47: a slow FANM / ECRB does not stop this write
		fanSentL = lv;                             // 1.5.44: for the fan trace
		fanSentOver = fanHeld;
		fanSentAt = tk;
		bool p2 = pm2Fan(lv, ret, usW);           // 1.5.51: EC port 2, read back in the same call
		if (p2) {
			m = "port 2";
			ok = wrote = true;
			fanVerifyL = lv;
			fanVerifyAt = tk;
		}
		OSNumber *o = p2 ? nullptr : OSNumber::withNumber(static_cast<unsigned long long>(lv), 32);
		if (o) {
			OSObject *params[1] = {o};
			t0 = latNow();
			IOReturn r = acpi->evaluateObject(m, &res, params, 1);
			latEc(t0, m, lv);
			usW = latUs(t0);
			if (!fanHaveW) {
				fanHaveW = r == kIOReturnSuccess ? 1 : 2;
				if (fanHaveW == 2) {               // no ACSM.FANW: SSDT-SENS older than 0x3502
					IOLog(LOGP "fan: SSDT-SENS has no ACSM.FANW (older than 0x3502): FANL as before\n");
					OSSafeReleaseNULL(res);
					m = "FANL";
					t0 = latNow();
					r = acpi->evaluateObject(m, &res, params, 1);
					latEc(t0, m, lv);
					usW = latUs(t0);
				}
			}
			o->release();
			OSNumber *n = OSDynamicCast(OSNumber, res);
			ok = r == kIOReturnSuccess && n && n->unsigned64BitValue() <= 0xFF;   // Ones = refused (EC not ready)
			if (n)
				ret = n->unsigned32BitValue();
			OSSafeReleaseNULL(res);
			wrote = true;
			fanWrites++;
			if (ok) {
				fanVerifyL = lv;
				fanVerifyAt = tk;
			}
		}
	}
	slow = slow || usW > 1000000;
	if (inTick && slow) {
		fanSlowTick = tk;
		if (!ok)
			guardFanDue = true;                    // not written or refused: again after the next tick's clock step
	}
	if (usM + usR + usW > 100000) {
		char rb[24];
		if (rd)
			snprintf(rb, sizeof(rb), "held %u", cur);
		else
			snprintf(rb, sizeof(rb), "unread");
		IOLog(LOGP "fan: level %u took %u ms: MUT1 %u ms%s, ECRB 0x5E %u ms (%s), %s %u ms%s (cores %d C, guard stage %u)\n",
			  lv, (usM + usR + usW) / 1000, usM / 1000, fanHaveM == 1 ? "" : " (no FANM)", usR / 1000, rb, m, usW / 1000,
			  skip ? " (not written: already there)" : !wrote ? " (not written: next tick)" : ok ? "" : " (refused)",
			  static_cast<int>(cpuDie), guardStage);
	}
	return ok;
}

// review of 1.5.48: the guard's floor and the hand-back to the firmware: one FANL (write and read-back inside MUT1),
// the same EC cost as 1.5.45 in the ticks that carry the guard's duty, so an EC stall holds the timer no longer than
// it did there. Always written (no ECRB 0x5E skip: 0x5E at the level can be the firmware's own regulator, not a held
// override), never put off, no next-tick read-back (the next FANS poll reads the level). Logged over 100 ms.
bool SMC5920G::fanWriteL(uint32_t lv, uint32_t &ret) {
	if (!acpi || !ecReady || lv < 1 || lv > 4)
		return false;
	fanSentL = lv;                                 // 1.5.44: for the fan trace
	fanSentOver = fanHeld;
	fanSentAt = ticks ? ticks : 1;
	uint64_t t0 = latNow();
	uint32_t usP = 0;
	bool p2 = pm2Fan(lv, ret, usP);                // 1.5.51: EC port 2, read back in the same call; else FANL as before
	bool ok = p2 || fanCall("FANL", lv, true, ret);
	uint32_t us = latUs(t0);
	if (us > 100000)
		IOLog(LOGP "fan: level %u took %u ms: %s%s (cores %d C, guard stage %u)\n", lv, us / 1000, p2 ? "port 2" : "FANL alone",
			  ok ? "" : " (refused)", static_cast<int>(cpuDie), guardStage);
	return ok;
}

// 1.5.47 (6b): the level written on the last tick, read back from EC 0x5E (logged when it differs or the read is slow)
void SMC5920G::fanVerify() {
	uint32_t lv = fanVerifyL, v = 0xFF;
	fanVerifyAt = 0;
	uint64_t t0 = latNow();
	bool ok = ecByte(0x5E, v);
	uint32_t us = latUs(t0);
	bool bad = !ok || v != lv;
	if (!bad && us <= 100000)
		return;
	if (bad && fanBadN++ >= 20 && (fanBadN % 10))
		return;
	if (ok)
		IOLog(LOGP "fan: level %u read back a tick later: EC 0x5E %u%s, ECRB %u ms\n", lv, v, bad ? " (not the level sent)" : "",
			  us / 1000);
	else
		IOLog(LOGP "fan: level %u read back a tick later: EC 0x5E unreadable, ECRB %u ms\n", lv, us / 1000);
}

// 1.5.47 (7): ACPI EC calls per second over the last 10 s, each with the awake seconds since boot (the kernel's
// uptime clock, which stops in sleep) for lining up with the trackpad's trip lines. ioreg ec-calls-10s, every tick;
// logged once per 10 s window with a second of 100 ms or more of EC calls or 30 calls or more (300 lines a boot, then
// every 10th such window).
void SMC5920G::ecRingPush(uint32_t n, uint32_t us) {
	if (ecSlowN != ecSlowPub) {                    // 1.5.48: ACPI EC calls over 500 ms since boot
		ecSlowPub = ecSlowN;
		setProperty("ec-slow-calls", static_cast<unsigned long long>(ecSlowPub), 32);
	}
	uint32_t i = ecRingI % 10;
	ecRingT[i] = static_cast<uint32_t>(latNow() / 1000000000ULL);
	ecRingN[i] = n;
	ecRingUs[i] = us;
	ecRingI++;
	uint32_t k = ecRingI < 10 ? ecRingI : 10, first = (ecRingI - k) % 10, sumN = 0, sumUs = 0;
	bool busy = false;
	char b[sizeof(ecRingTxt)];
	size_t o = 0;
	for (uint32_t j = 0; j < k && o < sizeof(b); j++) {
		uint32_t x = (first + j) % 10;
		sumN += ecRingN[x];
		sumUs = sumUs > 0xFFFFFFFFU - ecRingUs[x] ? 0xFFFFFFFFU : sumUs + ecRingUs[x];
		busy = busy || ecRingUs[x] >= 100000 || ecRingN[x] >= 30;
		int w = snprintf(b + o, sizeof(b) - o, j ? " %u" : "%u", ecRingN[x]);
		if (w > 0)
			o += static_cast<size_t>(w);
	}
	if (o < sizeof(b))
		snprintf(b + o, sizeof(b) - o, " = %u calls, %u ms; uptime %u - %u s", sumN, sumUs / 1000, ecRingT[first],
				 ecRingT[i]);
	if (strncmp(b, ecRingTxt, sizeof(ecRingTxt)) != 0) {
		strlcpy(ecRingTxt, b, sizeof(ecRingTxt));
		setProperty("ec-calls-10s", ecRingTxt);
	}
	if ((ecRingI % 10) == 0 && busy && (ecRingLogN++ < 300 || (ecRingLogN % 10) == 0)) {
		char ms[10 * 7 + 1];
		size_t p = 0;
		for (uint32_t j = 0; j < 10 && p < sizeof(ms); j++) {
			int w = snprintf(ms + p, sizeof(ms) - p, j ? " %u" : "%u", ecRingUs[(first + j) % 10] / 1000);
			if (w > 0)
				p += static_cast<size_t>(w);
		}
		IOLog(LOGP "EC calls each second: %s; ms each second: %s\n", ecRingTxt, ms);
	}
}

// ACSM.FANS -> {tach period, firmware level (EC 0x55), held level (EC 0x5E), EC 0x63, EC 0x60}
void SMC5920G::pollFanEc() {
	if (!ecReady)                                  // 1.5.42 gate: fan values stay as they were
		return;
	OSObject *res = nullptr;
	uint64_t ft0 = latNow();
	IOReturn fr = acpi ? acpi->evaluateObject("FANS", &res) : kIOReturnNotReady;
	if (acpi)
		latEc(ft0, "FANS");                        // 1.5.40
	if (fr != kIOReturnSuccess || !res) {
		OSSafeReleaseNULL(res);
		if (fanFails++ < 3)
			IOLog(LOGP "fan: ACSM.FANS failed\n");
		return;
	}
	uint32_t v[5] = {0xFFFF, 0xFF, 0xFF, 0xFF, 0xFF};
	OSArray *a = OSDynamicCast(OSArray, res);
	bool shape = a && a->getCount() >= 5;
	if (shape) {
		for (unsigned i = 0; i < 5; i++) {
			OSNumber *n = OSDynamicCast(OSNumber, a->getObject(i));
			v[i] = n ? n->unsigned32BitValue() : 0xFFFFFFFF;
		}
	}
	res->release();
	if (!shape || v[0] > 0xFFFF || v[1] > 0xFF || v[2] > 0xFF || v[3] > 0xFF || v[4] > 0xFF)
		return;
	if (v[0] == 0xFFFF && v[1] == 0xFF && v[2] == 0xFF)
		return;                                    // EC not ready (ECOK 0)
	fanPeriod = v[0];
	fanAuto = v[1];
	fanHeld = v[2];
	fanMode = v[3];
	fanEc60 = v[4];
	uint32_t rpm = fanRpm;
	if (fanPeriod == 0) {
		// no pulse since the EC's last capture: stopped, or one missed edge while spinning (hold the last value once)
		if (++fanZero >= 2 || fanHeld == 0)
			rpm = 0;
	} else if (fanPeriod >= 0x60) {               // shorter periods (> 10240 RPM) are capture glitches: keep the last
		fanZero = 0;
		rpm = fanScale / fanPeriod;
	}
	fanRpm = rpm;
	if (fanEc) {                                   // 1.5.52: stall warning, read only
		bool held = fanHeld >= 1 && fanHeld <= 4;
		if (rpm == 0 && held && cpuDie >= 60) {
			if (++fanStallN == 3) {
				setProperty("fan-stall", true);
				IOLog(LOGP "fan: no tach pulse for 3 polls with EC level %u held and cores at %d C (fan stalled or blocked?)\n",
					  fanHeld, static_cast<int>(cpuDie));
			}
		} else if (rpm > 0 && fanStallN) {
			if (fanStallN >= 3) {
				setProperty("fan-stall", false);
				IOLog(LOGP "fan: tach pulses again (%u RPM)\n", rpm);
			}
			fanStallN = 0;
		}
	}
	// 1.5.44b: FanMax (F0Mx) follows the fastest RPM read: two polls in a row over it, the lower of the two rounded up
	// to 50 RPM; never over 1.5 x level 4's top (a capture glitch). Read-out only: the fan control does not use it.
	uint32_t cap = fanWinRpm(4, true) * 3 / 2;
	if (fanPeriod >= 0x60 && rpm > fanMaxV && (!cap || rpm <= cap)) {
		if (fanOverPrev > fanMaxV) {
			uint32_t m = (rpm < fanOverPrev ? rpm : fanOverPrev) + 49;
			m -= m % 50;
			IOLog(LOGP "fan: %u RPM measured, FanMax (F0Mx) %u -> %u RPM\n", rpm, static_cast<uint32_t>(fanMaxV), m);
			fanMaxV = m;
			setProperty("fan-max-rpm", static_cast<unsigned long long>(m), 32);
		}
		fanOverPrev = rpm;
	} else {
		fanOverPrev = 0;
	}
	if (fanCtl)
		fanControl();
	fanTgtV = (fanHeld >= 1 && fanHeld <= 4) ? (fanWinRpm(fanHeld, false) + fanWinRpm(fanHeld, true)) / 2 : 0;
	fanPublish(0, "fan-period", fanPeriod);
	fanPublish(1, "fan-rpm", rpm);
	fanPublish(2, "fan-level-auto", fanAuto);
	fanPublish(3, "fan-level-held", fanHeld);
	fanFloorUpdate();                              // 1.5.44b: fan-floor-* (also without fan control)
	fanPublish(6, "fan-forced", fanForced ? 1 : 0);
	fanPublish(7, "fan-writes", fanWrites);
	publishFanMenu();
	fanTrace(rpm);                                 // 1.5.44
}

// 1.5.44 fan trace (see the header). Logging only: nothing here changes the fan or the clock.
void SMC5920G::fanTrace(uint32_t rpm) {
	if (!fanTraceOn)                               // 1.5.53: DEBUG, -smc5920g-fantrace or FanTrace = 1
		return;
	uint32_t top = fanWinRpm(4, true);
	if (!guardFan && !(top && rpm > top))
		return;
	uint32_t n = fanTraceN++;
	if (n >= 900 && (n % 10))
		return;
	char eb[12];
	IOLog(LOGP "fan trace: %u RPM (period %u, level-4 top %u); EC55 %u EC5E %u EC63 %02x EC60 %02x; FANL %u over %u, %u s ago; "
		  "floor level %u; cores %d C, sensor %s, stage %u, limit %u\n", rpm, fanPeriod, top, fanAuto, fanHeld, fanMode,
		  fanEc60, fanSentL, fanSentOver, fanSentAt ? ticks - fanSentAt : 0, fanFloorLvl, static_cast<int>(cpuDie),
		  ecTxt(eb, sizeof(eb), ecLast), guardStage, plimitWant);
	if (n % 10)
		return;
	char b[32 * 3 + 1];
	size_t o = 0;
	for (uint32_t a = 0x50; a < 0x70; a++, o += 3) {
		uint32_t v = 0;
		if (ecByte(a, v))
			snprintf(b + o, sizeof(b) - o, "%02x ", v & 0xFF);
		else
			snprintf(b + o, sizeof(b) - o, "-- ");
	}
	b[o - 1] = 0;
	IOLog(LOGP "fan trace: EC 0x50-0x6F %s\n", b);
}

// 1.5.53 heartbeat (see the header). Logging only; runs on the existing 1 s tick.
void SMC5920G::heartbeat() {
	if (asleep || (ticks % 30) != 0)
		return;
	int32_t ac = -1, pct = -1, chg = -1;
	OSDictionary *m = serviceMatching("AppleSmartBattery");
	OSIterator *it = m ? IOService::getMatchingServices(m) : nullptr;
	IOService *b = it ? OSDynamicCast(IOService, it->getNextObject()) : nullptr;
	if (b) {
		// review: copyProperty (retained); the battery driver replaces these objects from its own thread
		OSObject *xo = b->copyProperty("ExternalConnected"), *co = b->copyProperty("IsCharging");
		OSObject *uo = b->copyProperty("CurrentCapacity"), *mo = b->copyProperty("MaxCapacity");
		OSBoolean *x = OSDynamicCast(OSBoolean, xo), *c = OSDynamicCast(OSBoolean, co);
		OSNumber *cur = OSDynamicCast(OSNumber, uo), *max = OSDynamicCast(OSNumber, mo);
		if (x)
			ac = x->isTrue() ? 1 : 0;
		if (c)
			chg = c->isTrue() ? 1 : 0;
		if (cur && max && max->unsigned32BitValue())
			pct = static_cast<int32_t>((cur->unsigned32BitValue() * 100ULL) / max->unsigned32BitValue());
		OSSafeReleaseNULL(xo);
		OSSafeReleaseNULL(co);
		OSSafeReleaseNULL(uo);
		OSSafeReleaseNULL(mo);
	}
	OSSafeReleaseNULL(it);
	OSSafeReleaseNULL(m);
#ifdef SMC5920G_DEBUG
	uint32_t every = 60;
#else
	uint32_t every = 600;
#endif
	bool acChange = ac >= 0 && hbAc >= 0 && ac != hbAc;
	if (ac >= 0)
		hbAc = ac;
	if (!acChange && hbAt && ticks - hbAt < every)
		return;
	hbAt = ticks ? ticks : 1;
	char eb[12], txt[200];
	snprintf(txt, sizeof(txt), "up %u s, %s, battery %s%d %%%s; cores %d C, sensor %s; fan %u RPM, floor level %u; "
			 "stage %u, limit %u", ticks, ac == 1 ? "AC" : ac == 0 ? "on battery" : "AC unknown", pct < 0 ? "? " : "",
			 pct < 0 ? 0 : pct, chg == 1 ? " charging" : "", static_cast<int>(cpuDie), ecTxt(eb, sizeof(eb), ecLast),
			 fanRpm, fanFloorLvl, guardStage, plimitWant);
	setProperty("heartbeat", txt);
	IOLog(LOGP "heartbeat%s: %s\n", acChange ? (ac ? " (AC plugged in)" : " (AC pulled)") : "", txt);
}

void SMC5920G::publishFanMenu() {
	if (fanMenuPub != fanMenuLvl) {
		fanMenuPub = fanMenuLvl;
		setProperty("fan-menu-level", static_cast<unsigned long long>(fanMenuLvl), 32);
	}
	uint32_t table = (fanMode & 2) ? 1 : 0;
	if (fanTablePub != table) {
		fanTablePub = table;
		uint32_t w[8];
		for (uint32_t l = 1; l <= 4; l++) {
			w[(l - 1) * 2] = fanWinRpm(l, false);
			w[(l - 1) * 2 + 1] = fanWinRpm(l, true);
		}
		setProperty("fan-level-rpm", w, sizeof(w));
	}
}

// 1.5.44b: the fan floor (the levels fanControl always used: SMC minimum / forced target, the menu bar app's level, the
// thermal guard's level 4) and its keys, published when they change: fan-floor-level / fan-floor-rpm (the floor in
// force, 0 when none is), fan-floor-since (seconds after start when it began, 0 = none) and the text fan-floor.
void SMC5920G::fanFloorUpdate() {
	uint32_t floorRpm = fanReqMin;
	if ((fanForce & 1) && fanReqTgt > floorRpm)
		floorRpm = fanReqTgt;
	uint32_t lvl = fanLevelFor(floorRpm);
	const char *why = "SMC minimum speed";
	if (fanMenuLvl > lvl && fanMenuLvl <= 4) {
		lvl = fanMenuLvl;                          // 1.5.3: menu bar app minimum level
		why = "menu bar app";
	}
	if (guardFan) {
		lvl = 4;                                   // 1.5.18 thermal guard: top level while hot
		why = "thermal guard";
	}
	fanFloorRpm = floorRpm;
	fanFloorLvl = lvl;
	bool on = fanCtl && fanReg != 0xFF && ecReady;
	uint32_t pl = on ? lvl : 0;
	if (pl != fanFloorPubL) {
		fanFloorPubL = pl;
		fanFloorSince = pl ? (ticks ? ticks : 1) : 0;
		setProperty("fan-floor-since", static_cast<unsigned long long>(fanFloorSince), 32);
	}
	uint32_t low = pl ? fanWinRpm(pl, false) : 0;  // the slowest RPM of the level the floor holds
	fanPublish(4, "fan-floor-rpm", pl ? (floorRpm > low ? floorRpm : low) : 0);
	fanPublish(5, "fan-floor-level", pl);
	char b[sizeof(fanFloorTxt)];
	if (pl)
		snprintf(b, sizeof(b), "level %u since %u s (%s)", pl, fanFloorSince, why);
	else if (lvl)
		snprintf(b, sizeof(b), "level %u wanted (%s), not in force: %s", lvl, why,
				 fanCtl && fanReg != 0xFF ? "EC not ready" : "no fan control");
	else
		snprintf(b, sizeof(b), "none");
	if (strncmp(b, fanFloorTxt, sizeof(fanFloorTxt)) != 0) {
		strlcpy(fanFloorTxt, b, sizeof(fanFloorTxt));
		setProperty("fan-floor", fanFloorTxt);
	}
}

// Minimum-speed semantics of a real SMC: raise the regulator's level to the floor, never below the firmware's level.
void SMC5920G::fanControl() {
	if (!ecReady)                                  // 1.5.42 gate
		return;
	if (fanAuto > 4 || fanHeld > 4)
		return;                                    // not a state this firmware produces: leave the EC alone
	fanFloorUpdate();                              // 1.5.44b: the floor and its keys (same levels as before)
	uint32_t floorRpm = fanFloorRpm;
	uint32_t home = fanAuto;
	if (home == 0 && (fanEc60 & 0x20))
		home = 1;                                  // EC 0x60 bit 5 "fan always on": the firmware keeps level 1
	uint32_t got = 0;
	bool idle = idleFanWant(home);                 // 1.5.35: every poll, so a floor or the guard ends it (no stale hold)
	if (fanFloorLvl > home) {
		fanHandBack = 0;
		if (fanHeld != fanFloorLvl) {
			bool ok = fanWriteL(fanFloorLvl, got);     // review of 1.5.48: one FANL, as in 1.5.45
			if (!ok || (!fanForced && (!fanLogAt || ticks - fanLogAt >= 120))) {
				IOLog(LOGP "fan: floor %u RPM -> level %u (firmware level %u): %s (%u quiet changes before)\n", floorRpm,
					  fanFloorLvl, fanAuto, ok ? "set" : "FAILED", fanQuiet);
				fanLogAt = ticks ? ticks : 1;
				fanQuiet = 0;
			} else if (!fanForced) {
				fanQuiet++;                        // 1.5.26: the firmware moving between levels 3 and 4 under the floor
			}
		}
		fanForced = true;
		return;
	}
	// 1.5.35 idle curve: one level under the firmware's 2 or 3 while everything is cool (never below a floor, never 0)
	if (idle) {
		uint32_t lv = home - 1;
		if (lv < fanFloorLvl) lv = fanFloorLvl;
		if (lv < 1) lv = 1;
		fanHandBack = 0;
		bool off = fanSlowTick == (ticks ? ticks : 1);   // review of 1.5.47: put off to the next tick, not failed
		if (fanHeld != lv && !fanWrite(lv, got, true) && !off && (!fanLogAt || ticks - fanLogAt >= 120)) {
			IOLog(LOGP "fan: idle curve level %u (firmware level %u): FAILED\n", lv, home);
			fanLogAt = ticks ? ticks : 1;
		}
		fanForced = true;
		return;
	}
	if (!fanForced)
		return;
	if (fanHeld == home) {
		fanForced = false;
		fanHandBack = 0;
		if (!fanLogAt || ticks - fanLogAt >= 120) {
			IOLog(LOGP "fan: back to the firmware (level %u)\n", home);
			fanLogAt = ticks ? ticks : 1;
		}
		return;
	}
	if (fanHandBack++ >= 5) {
		fanForced = false;
		IOLog(LOGP "fan: firmware did not take the fan back (held %u, wants %u); left to its next level change\n", fanHeld, home);
		return;
	}
	if (home >= 1)
		fanWriteL(home, got);                      // review of 1.5.48: one FANL, as in 1.5.45
	else
		fanCall("FANA", 0, false, got);            // firmware wants it off: let its own step-down switch the fan off
}

// 1.5.35 idle fan curve with hysteresis (see the header). The cores (MSR die sensors) and the GPU die decide, CTMP is a
// backstop tied to the guard's fan floor. In: cores <= IdleFanC, GPU <= 62, CTMP <= GuardFanC - 8, for 30 s.
// Out at once: cores >= IdleFanC + 6, GPU >= 66, CTMP >= GuardFanC - 4, the guard's floor, a firmware level outside 2 - 3,
// the first 60 s after start or wake, or a missing reading.
bool SMC5920G::idleFanWant(uint32_t home) {
	if (!idleFanC)
		return false;
	int32_t c = cpuDie, g = gpuTemp > ecGpuTemp ? gpuTemp : ecGpuTemp, e = cpuProx;
	int32_t ci = static_cast<int32_t>(idleFanC), fc = static_cast<int32_t>(guardFanC);
	bool was = idleOn;
	const char *why = nullptr;
	if (c < 20 || c > 125 || g < 20 || g > 125 || e < 30 || e > 125)
		why = "a sensor not read";
	else if (guardFan)
		why = "thermal guard fan floor";
	else if (woke || ticks < 60)
		why = "start or wake";
	else if (home < 2 || home > 3)
		why = home < 2 ? "firmware level under 2" : "firmware level above 3";
	else if (fanFloorLvl >= home)
		why = "a minimum speed";
	else if (c >= ci + 6 || g >= 66 || e >= fc - 4)
		why = "warm";
	if (why) {
		idleOn = false;
		idleSince = 0;
	} else if (!idleOn) {
		if (c <= ci && g <= 62 && e <= fc - 8) {
			if (!idleSince)
				idleSince = ticks ? ticks : 1;
			if (ticks - idleSince >= 30)
				idleOn = true;
		} else {
			idleSince = 0;                          // between the in and out lines: wait, but do not count
		}
	}
	if (idleOn != was || idleOn != idleWas) {
		char b[128], eb[12];
		if (idleOn)
			snprintf(b, sizeof(b), "on: level %u for firmware level %u (cores %d C, GPU %d C, sensor %s)", home - 1, home, c, g,
					 ecTxt(eb, sizeof(eb), e));
		else
			snprintf(b, sizeof(b), "waiting (%s; cores %d C, GPU %d C, sensor %s)", why ? why : "cooling", c, g,
					 ecTxt(eb, sizeof(eb), e));
		setProperty("fan-idle", b);
		if (idleOn != was)
			IOLog(LOGP "fan: idle curve %s\n", b);
		idleWas = idleOn;
	}
	return idleOn;
}

int32_t SMC5920G::cfgSigned(OSObject *o, int32_t def) {
	OSNumber *n = OSDynamicCast(OSNumber, o);
	return n ? static_cast<int32_t>(n->unsigned32BitValue()) : def;
}

void SMC5920G::pollMch() {
	OSObject *res = nullptr;
	if (!acpi || acpi->evaluateObject("MCHT", &res) != kIOReturnSuccess || !res)
		return;
	OSArray *a = OSDynamicCast(OSArray, res);
	if (a && a->getCount() >= 3) {
		setProperty("mch-therm", a);
		OSNumber *tr = OSDynamicCast(OSNumber, a->getObject(2));
		if (tr && mchCalMul != 0) {
			int32_t t = (mchCalAdd + mchCalMul * static_cast<int32_t>(tr->unsigned32BitValue() & 0xFF)) / 100;
			if (t > 0 && t < 128)
				mchTemp = t;
		}
	}
	res->release();
}

void SMC5920G::addFanKeys() {
	SMC_DATA one[1] {1};
	VirtualSMCAPI::addKey(K('F','N','u','m'), vsmcPlugin.data,
		VirtualSMCAPI::valueWithData(one, sizeof(one), SmcKeyTypeUint8, nullptr, SMC_KEY_ATTRIBUTE_READ));
	SMC_DATA z[2] {0, 0};
	if (fanEc) {
		// F0ID {fds: type FAN_PWM_TACH, zone 0, location 0, pad, 12-byte name
		SMC_DATA desc[16] {0, 0, 0, 0, 'E', 'x', 'h', 'a', 'u', 's', 't', 0, 0, 0, 0, 0};
		VirtualSMCAPI::addKey(K('F','0','I','D'), vsmcPlugin.data,
			VirtualSMCAPI::valueWithData(desc, sizeof(desc), SmcKeyTypeFds, nullptr, SMC_KEY_ATTRIBUTE_READ));
		SMC_KEY_ATTRIBUTES rw = SMC_KEY_ATTRIBUTE_READ | (fanCtl ? SMC_KEY_ATTRIBUTE_WRITE : 0);
		VirtualSMCAPI::addKey(K('F','0','A','c'), vsmcPlugin.data,
			VirtualSMCAPI::valueWithData(z, sizeof(z), SmcKeyTypeFpe2, new FanKey(this, FanKey::Actual)));
		VirtualSMCAPI::addKey(K('F','0','M','n'), vsmcPlugin.data,
			VirtualSMCAPI::valueWithData(z, sizeof(z), SmcKeyTypeFpe2, new FanKey(this, FanKey::Min), rw));
		VirtualSMCAPI::addKey(K('F','0','M','x'), vsmcPlugin.data,
			VirtualSMCAPI::valueWithData(z, sizeof(z), SmcKeyTypeFpe2, new FanKey(this, FanKey::Max)));
		VirtualSMCAPI::addKey(K('F','0','T','g'), vsmcPlugin.data,
			VirtualSMCAPI::valueWithData(z, sizeof(z), SmcKeyTypeFpe2, new FanKey(this, FanKey::Target), rw));
		VirtualSMCAPI::addKey(K('F','S','!',' '), vsmcPlugin.data,
			VirtualSMCAPI::valueWithData(z, sizeof(z), SmcKeyTypeUint16, new FanKey(this, FanKey::Force), rw));
		return;
	}
	VirtualSMCAPI::addKey(K('F','0','A','c'), vsmcPlugin.data,
		VirtualSMCAPI::valueWithData(z, sizeof(z), SmcKeyTypeFpe2, new FanValue(&fanRpm)));
	VirtualSMCAPI::addKey(K('F','0','M','n'), vsmcPlugin.data,
		VirtualSMCAPI::valueWithData(z, sizeof(z), SmcKeyTypeFpe2, new FanValue(&fanMinV)));
	VirtualSMCAPI::addKey(K('F','0','M','x'), vsmcPlugin.data,
		VirtualSMCAPI::valueWithData(z, sizeof(z), SmcKeyTypeFpe2, new FanValue(&fanMaxV)));
}

// 1.5.58: radios through WMI. The 8730G's EC layout is not the 5920G's, so nothing here touches an EC offset. These are
// the documented Acer calls Linux acer-wmi makes (GUID 6AF4F258-..., method ids 1 / 2 read WLAN / Bluetooth, 4 / 5 set
// them, 32-bit argument and answer); acer-wmi loads on every public 8730 log. The PNP0C14 device and the method's name
// come from _WDG at run time. Assumed, not verified on an 8730G: the firmware switches the radio when
// its button is pressed; the next read then sees it and "wlan-radio" changes. ioreg: "wmi-radio" (what was found), "wmi-wdg" (raw _WDG of each device).
void SMC5920G::wmiFind() {
	static const uint8_t guid[16] = {0x58, 0xF2, 0xF4, 0x6A, 0x01, 0xB4, 0xFD, 0x42, 0xBE, 0x91, 0x3D, 0x4A, 0xC2, 0xD7, 0xC0, 0xD3};
	wmiLooked = true;
	uint32_t devs = 0;
	OSArray *raw = OSArray::withCapacity(3);
	static const char hids[3][9] = {"pnp0c14", "*pnp0c14", "PNP0C14"};
	for (uint32_t h = 0; h < 3 && !wmiDev; h++) if (OSDictionary *m = nameMatching(hids[h])) {
		if (OSIterator *it = getMatchingServices(m)) {
			while (OSObject *o = it->getNextObject()) {
				IOACPIPlatformDevice *d = OSDynamicCast(IOACPIPlatformDevice, o);
				OSObject *res = nullptr;
				if (!d || d->evaluateObject("_WDG", &res) != kIOReturnSuccess) {
					OSSafeReleaseNULL(res);
					continue;
				}
				devs++;
				if (OSData *w = OSDynamicCast(OSData, res)) {
					if (raw)
						raw->setObject(w);
					const uint8_t *b = static_cast<const uint8_t *>(w->getBytesNoCopy());
					for (uint32_t p = 0; b && !wmiDev && p + 20 <= w->getLength(); p += 20) {
						if (memcmp(b + p, guid, 16) || !(b[p + 19] & 2) || b[p + 16] < '0' || b[p + 16] > 'Z' ||
							b[p + 17] < '0' || b[p + 17] > 'Z')
							continue;
						snprintf(wmiMethod, sizeof(wmiMethod), "WM%c%c", b[p + 16], b[p + 17]);
						wmiDev = d;
						wmiDev->retain();
					}
				}
				OSSafeReleaseNULL(res);
			}
			it->release();
		}
		m->release();
	}
	if (raw) {
		if (raw->getCount())
			setProperty("wmi-wdg", raw);
		raw->release();
	}
	if (wmiDev && !wmiNote)                        // a button may send a WMI event: read then, not on the slow clock
		wmiNote = wmiDev->registerInterest(gIOGeneralInterest, [](void *t, void *, UInt32 type, IOService *, void *, vm_size_t) -> IOReturn {
			if (type == kIOACPIMessageDeviceNotification) {
				static_cast<SMC5920G *>(t)->radioBits = -1;
				static_cast<SMC5920G *>(t)->radioDirty = true;
			}
			return kIOReturnSuccess;
		}, this);
	wmiDevs = devs;
	wmiAnswers(devs);
}

// which radios answer; called again 10, 30 and 60 s after the first look while one of them has not
void SMC5920G::wmiAnswers(uint32_t devs) {
	uint32_t v[2] = {0xFF, 0xFF};
	for (uint32_t i = 0; wmiDev && i < 2; i++)
		if (wmiState(i, v[i]))
			wmiHas |= 1U << i;
	char t[112];
	snprintf(t, sizeof(t), "%s, %u WMI devices, WLAN %s, Bluetooth %s", wmiDev ? wmiMethod : "no Acer radio method", devs,
			 !(wmiHas & 1) ? "not answered" : v[0] ? "on" : "off", !(wmiHas & 2) ? "not answered" : v[1] ? "on" : "off");
	setProperty("wmi-radio", t);
	IOLog(LOGP "WMI radio: %s\n", t);
}

bool SMC5920G::wmiCall(uint32_t id, uint32_t in, uint32_t &out) {
	if (!wmiDev || asleep)
		return false;
	bool own = acpi && acpi->validateObject("WMRA") == kIOReturnSuccess;
	OSNumber *a = OSNumber::withNumber(0ULL, 32), *b = OSNumber::withNumber(static_cast<unsigned long long>(id), 32);
	OSData *c = OSData::withBytes(&in, sizeof(in));
	OSObject *res = nullptr;
	IOReturn r = kIOReturnNoMemory;
	if (a && b && c) {
		OSObject *params[3] = {a, b, c};
		r = own ? acpi->evaluateObject("WMRA", &res, params, 3) : wmiDev->evaluateObject(wmiMethod, &res, params, 3);
	}
	OSSafeReleaseNULL(a);
	OSSafeReleaseNULL(b);
	OSSafeReleaseNULL(c);
	bool ok = false;
	if (OSNumber *n = OSDynamicCast(OSNumber, res)) {
		out = n->unsigned32BitValue();
		ok = true;
	} else if (OSData *d = OSDynamicCast(OSData, res)) {
		if (d->getLength() >= sizeof(out)) {
			memcpy(&out, d->getBytesNoCopy(), sizeof(out));
			ok = true;
		}
	}
	OSSafeReleaseNULL(res);
	return r == kIOReturnSuccess && ok;
}

bool SMC5920G::wmiState(uint32_t dev, uint32_t &on) {
	uint32_t v = 0;
	if (!wmiCall(1 + (dev & 1), 0, v) || (v & 0xFF) > 1)
		return false;
	on = v & 0xFF;
	return true;
}

bool SMC5920G::wmiSet(uint32_t dev, bool on) {
	uint32_t v = 0, now = 0xFF;
	bool ok = (wmiHas & (1U << (dev & 1))) && wmiCall(4 + (dev & 1), on ? 1 : 0, v);
	bool sent = ok;
	for (int i = 0; ok && i < 4; i++) {            // up to 0.3 s: this holds the work loop, and the thermal guard with it
		if ((wmiState(dev, now) && now == (on ? 1U : 0U)) || i == 3)
			break;
		IOSleep(100);
	}
	ok = ok && now == (on ? 1U : 0U);
	wmiSoon = sent && !ok ? 4 : 0;                 // the read right after the switch and the next three ticks
	wmiWant = (dev & 1) << 1 | (on ? 1U : 0U);
	char t[64];
	snprintf(t, sizeof(t), "%s %s: %s", (dev & 1) ? "Bluetooth" : "WLAN", on ? "on" : "off", ok ? "ok (WMI)" : "FAILED (WMI)");
	setProperty("radio-last-switch", t);
	IOLog(LOGP "radio %s\n", t);
	return ok;
}

void SMC5920G::pollRadios() {
	if (wmiOn) {
		if (!acpi || !ecReady || asleep)
			return;
		static const uint32_t retry[3] = {10, 30, 60};
		if (!wmiLooked) {
			wmiFind();
			wmiAt = ticks;
		} else if (wmiDev && wmiHas != 3 && wmiTry < 3 && ticks - wmiFirst >= retry[wmiTry]) {
			wmiTry++;
			wmiAnswers(wmiDevs);
		} else if (radioBits != -1 && !wmiSoon && ticks - wmiAt < 30) {
			return;
		}
		if (wmiTry == 0 && wmiFirst == 0)
			wmiFirst = ticks ? ticks : 1;
		wmiAt = ticks;
		if (radioBits == -1)
			radioBits = -2;                        // asked once; without an answer the next try is 30 s away
		if (wmiSoon)
			wmiSoon--;
		uint32_t bits = 0, on = 0;
		for (uint32_t i = 0; i < 2; i++) {
			if (!(wmiHas & (1U << i)))
				continue;
			if (!wmiState(i, on))
				return;                            // no answer this time: keep the last state
			bits |= on << i;
		}
		if ((bits >> (wmiWant >> 1) & 1) == (wmiWant & 1))
			wmiSoon = 0;                           // the switch has shown up
		if (!wmiHas || static_cast<int32_t>(bits) == radioBits)
			return;
		radioBits = static_cast<int32_t>(bits);
		if (wmiHas & 1)
			setProperty("wlan-radio", (bits & 1) ? kOSBooleanTrue : kOSBooleanFalse);
		if (wmiHas & 2)
			setProperty("bt-radio", (bits & 2) ? kOSBooleanTrue : kOSBooleanFalse);
		messageClients(kIOMessageServicePropertyChange);
		return;
	}
	// 1.5.39: the radio bits are EC 0x60 bit 6 (WLST) and bit 7 (BLTS) per the 5920G DSDT EC0 field, the byte
	// radioGates has just read; SSDT-SENS RFEC returns WLST | BLTS << 1 from the same byte. RFEC only if that read failed.
	UInt32 v = 0xFF;
	if (radioGates())
		v = (static_cast<uint32_t>(gateByte) >> 6) & 3;
	else {
		if (!acpi || !ecReady)                     // 1.5.42 gate
			return;
		uint64_t t0 = latNow();
		IOReturn rr = acpi->evaluateInteger("RFEC", &v);
		latEc(t0, "RFEC");                         // 1.5.40
		if (rr != kIOReturnSuccess || v == 0xFF)
			return;
	}
	int32_t bits = static_cast<int32_t>(v & 3);
	if (bits == radioBits)
		return;
	radioBits = bits;
	setProperty("wlan-radio", (bits & 1) ? kOSBooleanTrue : kOSBooleanFalse);
	setProperty("bt-radio", (bits & 2) ? kOSBooleanTrue : kOSBooleanFalse);
	messageClients(kIOMessageServicePropertyChange);
}

bool SMC5920G::setRadio(uint32_t dev, bool on) {
	if (wmiOn)
		return wmiSet(dev, on);
	if (!acpi || !ecReady)                         // 1.5.42 gate (RFST, RFEC)
		return false;
	OSNumber *a = OSNumber::withNumber(static_cast<unsigned long long>(dev), 32);
	OSNumber *b = OSNumber::withNumber(on ? 1ULL : 0ULL, 32);
	if (!a || !b) {
		OSSafeReleaseNULL(a);
		OSSafeReleaseNULL(b);
		return false;
	}
	OSObject *params[2] = {a, b};
	OSObject *res = nullptr;
	IOReturn r = acpi->evaluateObject("RFST", &res, params, 2);
	a->release();
	b->release();
	OSNumber *n = OSDynamicCast(OSNumber, res);
	uint64_t st = n ? n->unsigned64BitValue() : ~0ULL;
	OSSafeReleaseNULL(res);
	// 1.5.24: RFST answers the EC's state after the switch (SSDT-RADIO v6 waits for it, v5 does not): check it
	const uint32_t want = on ? 1 : 0, bit = dev & 1;
	auto ecSays = [this, bit]() -> int32_t {
		UInt32 v = 0xFF;
		if (acpi->evaluateInteger("RFEC", &v) != kIOReturnSuccess || v == 0xFF)
			return -1;
		return static_cast<int32_t>((v >> bit) & 1);
	};
	bool ok = r == kIOReturnSuccess;
	const char *how = "ACPI error";
	if (ok && st > 1) {
		how = "sent, EC not readable";
	} else if (ok && st == want) {
		how = "ok, EC confirms";
	} else if (ok) {
		IOSleep(300);
		int32_t now = ecSays();
		if (now == static_cast<int32_t>(want)) {
			how = "ok, EC followed after 0.3 s";
		} else {
			uint32_t fs = 0;
			forceRadio(bit, on, fs);
			now = ecSays();
			if (now == static_cast<int32_t>(want)) {
				how = "ok after a second, forced request";
			} else {
				ok = false;
				radioSwitchFails++;
				setProperty("radio-switch-fails", static_cast<unsigned long long>(radioSwitchFails), 32);
				int32_t fw = radioFirmware(bit);
				how = fw < 0 ? "FAILED: the EC did not follow" : fw == static_cast<int32_t>(want) ?
					"FAILED: the EC did not follow (firmware says it did)" : "FAILED: neither the EC nor the firmware followed";
			}
		}
	}
	snprintf(radioLast, sizeof(radioLast), "%s %s: %s", bit ? "Bluetooth" : "WLAN", on ? "on" : "off", how);
	setProperty("radio-last-switch", radioLast);
	IOLog(LOGP "%s radio -> %s (%s)\n", bit ? "Bluetooth" : "WLAN", on ? "on" : "off", how);
	return ok;
}

// 1.5.24: EC0.RFSW with f = 1 - the SMI goes out even when the EC already reports that state (a card that still sees
// W_DISABLE# with WLST on; a switch the EC did not take the first time). status: RFSW's answer (v6: 1 confirmed,
// 2 not followed, 3 EC not readable; v5: 1 sent).
bool SMC5920G::forceRadio(uint32_t dev, bool on, uint32_t &status) {
	IOACPIPlatformDevice *ec = ecDevice();
	status = 0;
	if (!ec || !ecReady)                            // 1.5.42 gate (EC0.RFSW)
		return false;
	OSNumber *p[3] = {OSNumber::withNumber(static_cast<unsigned long long>(dev & 1), 32),
					  OSNumber::withNumber(on ? 1ULL : 0ULL, 32), OSNumber::withNumber(1ULL, 32)};
	if (!p[0] || !p[1] || !p[2]) {
		for (size_t i = 0; i < 3; i++)
			OSSafeReleaseNULL(p[i]);
		return false;
	}
	OSObject *params[3] = {p[0], p[1], p[2]};
	OSObject *res = nullptr;
	IOReturn r = ec->evaluateObject("RFSW", &res, params, 3);
	for (size_t i = 0; i < 3; i++)
		p[i]->release();
	OSNumber *n = OSDynamicCast(OSNumber, res);
	status = n ? n->unsigned32BitValue() : 0;
	OSSafeReleaseNULL(res);
	IOLog(LOGP "%s radio: forced %s request (%s, RFSW %u)\n", dev ? "Bluetooth" : "WLAN", on ? "on" : "off",
		  r == kIOReturnSuccess ? "ok" : "ACPI error", status);
	return r == kIOReturnSuccess && status != 2;
}

// 1.5.24: the firmware's own answer (ACSM.RFGT = WMID.PHSR (1, dev) & 1, one SMI): only for a failed switch's log.
int32_t SMC5920G::radioFirmware(uint32_t dev) {
	OSNumber *a = OSNumber::withNumber(static_cast<unsigned long long>(dev & 1), 32);
	if (!a)
		return -1;
	OSObject *params[1] = {a};
	OSObject *res = nullptr;
	IOReturn r = acpi->evaluateObject("RFGT", &res, params, 1);
	a->release();
	OSNumber *n = OSDynamicCast(OSNumber, res);
	int32_t v = (r == kIOReturnSuccess && n) ? static_cast<int32_t>(n->unsigned32BitValue() & 1) : -1;
	OSSafeReleaseNULL(res);
	return v;
}

// SSDT-SENS ACSM.RFCY -> SSDT-RADIO EC0.RFCY: radio off (W_DISABLE#), 0.5 s, on - restarts a card or BT module that
// did not come back by itself.
bool SMC5920G::cycleRadio(uint32_t dev) {
	if (wmiOn) {
		bool off = wmiSet(dev, false);
		IOSleep(500);
		bool ok = wmiSet(dev, true) && off;
		radioCycles[dev & 1]++;
		setProperty((dev & 1) ? "bt-radio-cycles" : "wlan-radio-cycles", static_cast<unsigned long long>(radioCycles[dev & 1]), 32);
		return ok;
	}
	if (!acpi || !ecReady)                         // 1.5.42 gate (RFCY)
		return false;
	OSNumber *a = OSNumber::withNumber(static_cast<unsigned long long>(dev), 32);
	if (!a)
		return false;
	OSObject *params[1] = {a};
	OSObject *res = nullptr;
	IOReturn r = acpi->evaluateObject("RFCY", &res, params, 1);
	a->release();
	OSNumber *n = OSDynamicCast(OSNumber, res);
	uint32_t st = n ? n->unsigned32BitValue() : 0xFFFFFFFF;
	OSSafeReleaseNULL(res);
	IOLog(LOGP "%s radio power-cycled (%s, now %s)\n", dev ? "Bluetooth" : "WLAN", r == kIOReturnSuccess ? "ok" : "ACPI error",
		  st == 1 ? "on" : st == 0 ? "off" : "unknown");
	// counter for acer-wifi-sync: a cycle is too short for its 2 s radio poll, so it watches this to restart AirPort power
	radioCycles[dev & 1]++;
	setProperty((dev & 1) ? "bt-radio-cycles" : "wlan-radio-cycles", static_cast<unsigned long long>(radioCycles[dev & 1]), 32);
	return r == kIOReturnSuccess && st == 1;
}

// bios-acer-1216 (owner 16 Dec: BIOS controls in the pane, as the XPS has): the setup items of acer_bios.h, read and written
// in CMOS. RTC bank: ports 70/71 (index bit 7 = 0, NMI on, as Linux does); upper bank: ports 72/73.
#define ACER_BIOS_NO_TEXT
#include "acer_bios.h"
#include <IOKit/IOUserClient.h>                       // clientHasPrivilege: only the person at the laptop may write
static uint8_t cmosIn(int bank, uint8_t i) {
	outb8(bank ? 0x72 : 0x70, bank ? i : static_cast<uint8_t>(i & 0x7F));
	return inb8(bank ? 0x73 : 0x71);
}
static void cmosOut(int bank, uint8_t i, uint8_t v) {   // SMC8730G: never writes CMOS (8730G map unknown)
	(void)bank; (void)i; (void)v;
}
static uint16_t cmosSum() {
	uint16_t s = 0;
	for (int i = ACER_BIOS_RTC_SUM_LO; i <= ACER_BIOS_RTC_SUM_HI; i++)
		s = static_cast<uint16_t>(s + cmosIn(0, static_cast<uint8_t>(i)));
	return s;
}
// call with interrupts off. out[] = each item's option (0xFF: unknown). 0 = the layout is the one acer_bios.h knows,
// 1 = checksum mismatch, 2 = an item outside its options
static int biosScan(uint8_t *out) {
	uint16_t have = static_cast<uint16_t>(cmosIn(0, 0x2E) << 8 | cmosIn(0, 0x2F));
	int bad = 0;
	for (int k = 0; k < ACER_BIOS_COUNT; k++) {
		const unsigned char *l = kAcerBiosLoc[k];
		uint8_t v = static_cast<uint8_t>((cmosIn(l[0], l[1]) >> l[2]) & ((1 << l[3]) - 1));
		out[k] = v < l[4] ? v : 0xFF;
		if (v >= l[4])
			bad = 1;
	}
	return have != cmosSum() ? 1 : bad ? 2 : 0;
}
// char arrays, not pointer tables (see perfSample): a ?: chain of strings became a switch table of pointers
static const char kBiosWhy[6][80] = {"ok", "refused: the RTC checksum does not match (not the 5920G BIOS 1.3813 layout)",
	"refused: a setting is outside its options (not the 5920G BIOS 1.3813 layout)", "refused: off (-smc5920g-nobios)",
	"refused: not a setting this driver may change", "failed: the value did not stay"};
static const char *biosWhy(int r) { return kBiosWhy[r >= 0 && r < 5 ? r : 5]; }
// item << 8 | option, or -1 for a read only. On the work loop.
static int biosRun(int req, uint8_t *out) {
	(void)out; (void)req;                          // SMC8730G: the 5920G BIOS-settings layout is not the 8730G's
	return 3;
	boolean_t ints = ml_set_interrupts_enabled(false);
	int r = biosScan(out);
	if (r == 0 && req >= 0) {
		int k = req >> 8, o = req & 0xFF;
		if (k >= ACER_BIOS_COUNT || !kAcerBiosLoc[k][5] || o >= kAcerBiosLoc[k][4])
			r = 4;
		else {
			const unsigned char *l = kAcerBiosLoc[k];
			uint8_t m = static_cast<uint8_t>(((1 << l[3]) - 1) << l[2]);
			uint8_t b = cmosIn(l[0], l[1]), nb = static_cast<uint8_t>((b & ~m) | ((o << l[2]) & m));
			if (nb != b) {
				cmosOut(l[0], l[1], nb);
				if (!l[0] && l[1] >= ACER_BIOS_RTC_SUM_LO && l[1] <= ACER_BIOS_RTC_SUM_HI) {
					uint16_t sum = cmosSum();
					cmosOut(0, 0x2E, static_cast<uint8_t>(sum >> 8));
					cmosOut(0, 0x2F, static_cast<uint8_t>(sum & 0xFF));
				}
			}
			r = biosScan(out);
			if (r == 0 && out[k] != o)
				r = 5;
		}
	}
	ml_set_interrupts_enabled(ints);
	return r;
}

IOReturn SMC5920G::setProperties(OSObject *properties) {
	OSDictionary *d = OSDynamicCast(OSDictionary, properties);
	if (!d)
		return kIOReturnBadArgument;
	if (asleep)
		return kIOReturnNotReady;                  // sleep / wake in progress: no SMI, no EC traffic
	// bios-acer-1216: BIOS setup items (acer_bios.h); a call with only these keys returns here
	static const char biosRd[12] = "bios-read", biosSt[12] = "bios-set";
	OSBoolean *brd = OSDynamicCast(OSBoolean, d->getObject(biosRd));
	OSNumber *bst = OSDynamicCast(OSNumber, d->getObject(biosSt));
	if ((brd && brd->isTrue()) || bst) {
		if (bst && IOUserClient::clientHasPrivilege(current_task(), kIOClientPrivilegeLocalUser) != kIOReturnSuccess) {
			setProperty("bios-state", "refused: only someone signed in at this laptop may change BIOS settings");
			IOLog(LOGP "bios: a change from a process not at this laptop's screen was refused\n");
			return kIOReturnNotPrivileged;
		}
		struct Bios { int req, r; uint8_t v[ACER_BIOS_COUNT]; } br {bst ? static_cast<int>(bst->unsigned32BitValue() & 0xFFFF) : -1, 0, {0}};
		IOReturn gr = workloop ? workloop->runAction([](OSObject *, void *arg, void *, void *, void *) -> IOReturn {
			auto b = static_cast<Bios *>(arg);
			b->r = biosRun(b->req, b->v);
			return kIOReturnSuccess;
		}, this, &br) : kIOReturnNotReady;
		if (gr != kIOReturnSuccess)
			return gr;
		if (br.r == 3)
			memset(br.v, 0xFF, sizeof(br.v));
		setProperty("bios", br.v, sizeof(br.v));
		setProperty("bios-state", biosWhy(br.r));
		if (bst)
			IOLog(LOGP "bios: item %d -> option %d: %s\n", br.req >> 8, br.req & 0xFF, biosWhy(br.r));
		if (d->getCount() == static_cast<unsigned>((brd ? 1 : 0) + (bst ? 1 : 0)))
			return br.r == 0 ? kIOReturnSuccess : br.r == 4 ? kIOReturnBadArgument : kIOReturnNotPermitted;
	}
	// char arrays, not pointer tables (see perfSample)
	static const char keys[2][16] = {"wlan-radio", "bt-radio"};
	static const char cycKeys[2][20] = {"wlan-radio-cycle", "bt-radio-cycle"};
	bool want[2] = {false, false}, on[2] = {false, false}, cyc[2] = {false, false}, any = false;
	// 1.5.3: menu bar app fan floor (0 automatic, 1-4 minimum EC level). Only a stored request: the next fan poll
	// (2 s, on the work loop) applies it through fanControl(), like an SMC F0Mn write.
	static const char fanKey[16] = "fan-menu-level";
	OSNumber *fl = OSDynamicCast(OSNumber, d->getObject(fanKey));
	if (fl) {
		uint32_t lv = fl->unsigned32BitValue();
		if (!fanCtl || !fanEc)
			return kIOReturnNotPermitted;
		if (lv > 4)
			return kIOReturnBadArgument;
		if (lv != fanMenuLvl) {
			fanMenuLvl = lv;
			IOLog(LOGP "fan: menu minimum level %u%s\n", lv, lv ? "" : " (automatic)");
		}
		setProperty("fan-menu-level", static_cast<unsigned long long>(lv), 32);   // at once, for the app's next read
		fanMenuPub = lv;
	}
	// 1.5.19: cool mode (pane): 0 off, 70 - 100 = the temperature the P-state limit starts at
	static const char coolKey[12] = "cool-mode";
	OSNumber *cm = OSDynamicCast(OSNumber, d->getObject(coolKey));
	if (cm) {
		uint32_t c = cm->unsigned32BitValue();
		if (!guardOn)
			return kIOReturnNotPermitted;
		if (c && (c < 70 || c > 100))
			return kIOReturnBadArgument;
		if (c != guardCool) {
			struct Cool { SMC5920G *t; uint32_t c; } cr {this, c};
			if (workloop)                              // 1.5.29: between two ticks, never during one
				workloop->runAction([](OSObject *, void *arg, void *, void *, void *) -> IOReturn {
					auto r = static_cast<Cool *>(arg);
					r->t->applyCool(r->c);
					return kIOReturnSuccess;
				}, this, &cr);
			else
				applyCool(c);
			if (c)
				IOLog(LOGP "cool mode from %u C (fan floor from %u C, modulation from %u C)\n", c, c - 8, c + 8);
			else
				IOLog(LOGP "cool mode off\n");
		}
		setProperty("cool-mode", static_cast<unsigned long long>(guardCool), 32);
	}
	// 1.5.4: WLAN LED mode (pane / menu bar app): 0 follows the radio, 1 always on, 2 always off. Applied by the
	// next timer tick (on the work loop), which re-reads the radio state as well.
	static const char ledKey[16] = "wlan-led-mode";
	OSNumber *lm = OSDynamicCast(OSNumber, d->getObject(ledKey));
	if (lm) {
		uint32_t m = lm->unsigned32BitValue();
		if (m > 2)
			return kIOReturnBadArgument;
		if (m != ledMode)
			IOLog(LOGP "WLAN LED mode %u\n", m);
		ledMode = static_cast<uint8_t>(m);
		ledState = -1;
		radioDirty = true;
		setProperty("wlan-led-mode", static_cast<unsigned long long>(m), 32);
	}
	// 1.5.5: which GPIO drives the light - 0xFF automatic (SPROM / b43 default), else GPIO 0-3, | 0x80 active low.
	// The pin used before is put back as the card had it on the next tick.
	static const char gpioKey[16] = "wlan-led-user";
	OSNumber *lg = OSDynamicCast(OSNumber, d->getObject(gpioKey));
	if (lg) {
		uint32_t v = lg->unsigned32BitValue();
		if (v != 0xFF && (v & ~0x83U))
			return kIOReturnBadArgument;
		if (v != ledUser)
			IOLog(LOGP "WLAN LED GPIO %s\n", v == 0xFF ? "automatic" : "set by the user");
		ledUser = static_cast<uint8_t>(v);
		ledState = -1;
		radioDirty = true;
		setProperty("wlan-led-user", static_cast<unsigned long long>(v), 32);
	}
	for (uint32_t dev = 0; dev < 2; dev++) {
		OSBoolean *b = OSDynamicCast(OSBoolean, d->getObject(keys[dev]));
		if (b) { want[dev] = true; on[dev] = b->isTrue(); any = true; }
		OSBoolean *c = OSDynamicCast(OSBoolean, d->getObject(cycKeys[dev]));
		if (c && c->isTrue()) { cyc[dev] = true; any = true; }
	}
	if (!any)
		return (fl || cm || lm || lg) ? kIOReturnSuccess : kIOReturnUnsupported;   // 1.5.22: cm too (a cool-mode-only call said "unsupported")
	struct Req { SMC5920G *t; bool *want, *on, *cyc; IOReturn ret; } req {this, want, on, cyc, kIOReturnSuccess};
	// on the work loop: never at the same time as a timer tick (ACPI EC reads, EC trace port writes)
	IOReturn gr = workloop ? workloop->runAction([](OSObject *, void *arg, void *, void *, void *) -> IOReturn {
		auto r = static_cast<Req *>(arg);
		for (uint32_t dev = 0; dev < 2; dev++) {
			if (r->cyc[dev] && !r->t->cycleRadio(dev))
				r->ret = kIOReturnError;
			else if (!r->cyc[dev] && r->want[dev] && !r->t->setRadio(dev, r->on[dev]))
				r->ret = kIOReturnError;
		}
		r->t->radioBits = -1;                      // republish on the next poll
		r->t->pollRadios();
		return kIOReturnSuccess;
	}, this, &req) : kIOReturnNotReady;
	return gr == kIOReturnSuccess ? req.ret : gr;
}

void SMC5920G::addTemp(SMC_KEY key, const volatile int32_t *src) {
	SMC_DATA d[2] {0, 0};
	VirtualSMCAPI::addKey(key, vsmcPlugin.data,
		VirtualSMCAPI::valueWithData(d, sizeof(d), SmcKeyTypeSp78, new TempValue(src)));
}

void SMC5920G::sortKeys() {
	// VirtualSMC needs the storage sorted by key; qsort is not exported to kexts on 10.6.
	auto *kv = const_cast<VirtualSMCKeyValue *>(vsmcPlugin.data.data());
	size_t n = vsmcPlugin.data.size();
	for (size_t i = 1; i < n; i++) {
		for (size_t j = i; j > 0 && VirtualSMCKeyValue::compare(&kv[j - 1], &kv[j]) > 0; j--) {
			uint8_t tmp[sizeof(VirtualSMCKeyValue)];
			memcpy(tmp, &kv[j - 1], sizeof(VirtualSMCKeyValue));
			memcpy(&kv[j - 1], &kv[j], sizeof(VirtualSMCKeyValue));
			memcpy(&kv[j], tmp, sizeof(VirtualSMCKeyValue));
		}
	}
}

// ------------------------------------------------------------------------------------------------------------------
// 1.5.0 sleep / wake (see the header)

// EC host port 2: 0x68 data, 0x6C command / status (bit 1 = IBF). One LPC inb takes about 1 us, so 3000 polls bound
// a wait to a few ms; after 3 timeouts the port is given up for this boot.
bool SMC5920G::pm2Wait() {
	for (uint32_t i = 0; i < 3000; i++)
		if (!(inb8(0x6C) & 0x02))
			return true;
	return false;
}

// 1.5.51: fan level -> EC RAM 0x5E through port 2 (see the header). True only when written AND read back as lv; false
// means "use ACPI FANW / FANL now" (route off, lock busy, port timeout, or the read-back missed). Interrupts off only
// for the four port bytes, as in crumb(); the read-back (ECRB) runs with interrupts on.
bool SMC5920G::pm2Fan(uint32_t lv, uint32_t &ret, uint32_t &us) {
	if (!pm2FanOn || pm2Dead || lv < 1 || lv > 4)
		return false;
	uint64_t t0 = latNow();
	boolean_t ints = ml_set_interrupts_enabled(false);
	uint64_t lt0 = mach_absolute_time();
	bool got = false, ok = false;
	for (uint32_t n = 0; n < 100000 && !got; n++) {
		got = __sync_bool_compare_and_swap(&pm2Lock, 0U, 1U);
		if (!got)
			asm volatile ("pause");
	}
	if (got) {
		ok = pm2Wait();
		if (ok) { outb8(0x6C, 0x08); ok = pm2Wait(); }
		if (ok) { outb8(0x68, 0x5E); ok = pm2Wait(); }
		if (ok) { outb8(0x6C, 0x06); ok = pm2Wait(); }
		if (ok) { outb8(0x68, static_cast<uint8_t>(lv)); ok = pm2Wait(); }
		if (!ok && ++pm2Fails >= 3)
			pm2Dead = true;
		__sync_lock_release(&pm2Lock);
	}
	uint64_t lt1 = mach_absolute_time();
	ml_set_interrupts_enabled(ints);
	latMax(latTrcBoot, latSpan(lt0, lt1));
	uint32_t back = 0xFF;
	bool seen = ok && ecByte(0x5E, back) && back == lv;
	us = latUs(t0);
	if (seen) {
		pm2FanMiss = 0;
		pm2FanN++;
		fanWrites++;
		ret = lv;
		return true;
	}
	if (!got)
		return false;                              // the sleep trace holds the port this instant: ACPI this once
	pm2FanFall++;
	if (ok && ++pm2FanMiss >= 3) {
		pm2FanOn = false;
		setProperty("fan-write-path", "ACPI FANW / FANL (port-2 write not seen at EC 0x5E)");
		IOLog(LOGP "fan: port-2 write of level %u read back 0x%x, 3 in a row: ACPI fan writes from now on\n", lv, back);
	} else if (pm2Dead) {
		pm2FanOn = false;
		setProperty("fan-write-path", "ACPI FANW / FANL (EC port 0x68/0x6C not answering)");
		IOLog(LOGP "fan: EC port 2 not answering: ACPI fan writes from now on\n");
	}
	return false;
}

// EC RAM [off] = val: command 0x08 + data byte = address (EC 0x101CC), command 0x06 + data byte = value, stored by the
// EC firmware at 0x10300 + address, which is ACPI EC RAM offset `off` (port-2 data routine 0x97F4). Only 0xF0-0xFE are
// ever written. No ACPI, no sleeping locks: safe from the PM trace handler and the platform actions (interrupts off on
// the boot CPU). 1.5.0 / 1.5.1 sent 0x98 / 0x96, which the firmware treats as "EC 0x63 bits 0-1 = data & 3" (see the
// header): never again.
void SMC5920G::crumb(uint8_t off, uint8_t val) {
	if (!traceArmed || pm2Dead || off < CrBase || off >= CrEnd || off == CrGpu)
		return;                                    // 1.5.34: 0xFE (CrGpu) is SSDT-RADIO v7's saved radio choice
	uint32_t i = off - CrBase;
	if ((crumbKnown & (1U << i)) && crumbVal[i] == val)
		return;
	boolean_t ints = ml_set_interrupts_enabled(false);
	uint64_t lt0 = mach_absolute_time();           // 1.5.40
	bool got = false;
	for (uint32_t n = 0; n < 1000000 && !got; n++) {
		got = __sync_bool_compare_and_swap(&pm2Lock, 0U, 1U);
		if (!got)
			asm volatile ("pause");
	}
	if (got) {
		bool ok = pm2Wait();
		if (ok) { outb8(0x6C, 0x08); ok = pm2Wait(); }
		if (ok) { outb8(0x68, off);  ok = pm2Wait(); }
		if (ok) { outb8(0x6C, 0x06); ok = pm2Wait(); }
		if (ok) { outb8(0x68, val);  ok = pm2Wait(); }
		if (ok) {
			crumbVal[i] = val;
			crumbKnown |= 1U << i;
		} else {
			crumbKnown &= ~(1U << i);
			if (++pm2Fails >= 3)
				pm2Dead = true;
		}
		__sync_lock_release(&pm2Lock);
	}
	uint64_t lt1 = mach_absolute_time();
	ml_set_interrupts_enabled(ints);
	latMax(latTrcBoot, latSpan(lt0, lt1));         // 1.5.40: trace writes, kept out of irqoff-us-max
}

// The previous boot's record, through ACPI (ACSM.ECDM = EC RAM 0x00-0xFE), before anything is written.
void SMC5920G::readLastRecord() {
	// 1.5.20: ACSM.ECDM fails on this AppleACPIPlatform (0xe00002bc, 26 Nov logs), so the trace bytes come one ECRB at a time
	uint8_t b[256] = {0};
	OSObject *dump = nullptr;
	bool have = false;
	if (acpi && acpi->evaluateObject("ECDM", &dump) == kIOReturnSuccess && dump) {
		OSData *d = OSDynamicCast(OSData, dump);
		if (d && d->getLength() >= CrEnd) {
			memcpy(b, d->getBytesNoCopy(), CrEnd);
			have = true;
		}
	}
	OSSafeReleaseNULL(dump);
	if (!have) {
		have = true;
		for (uint32_t i = CrBase; i < CrEnd && have; i++) {
			uint32_t v = 0;
			if (ecByte(i, v)) b[i] = static_cast<uint8_t>(v);
			else have = false;
		}
	}
	if (!have)
		return;
	bool zero = true;
	for (uint32_t i = 0; i < CrEnd - CrBase; i++) {
		lastRec[i] = b[CrBase + i];
		if (lastRec[i] && CrBase + i != CrGpu) zero = false;   // 1.5.34: 0xFE belongs to SSDT-RADIO v7
	}
	lastValid = lastRec[0] == CrumbMagic;
	if (!lastValid)
		IOLog(LOGP "EC RAM 0xF0-0xF3 at boot: %02x %02x %02x %02x (no trace record survived)\n", lastRec[0], lastRec[1],
			  lastRec[2], lastRec[3]);
	if (lastValid || zero) {
		for (uint32_t i = 0; i < CrEnd - CrBase; i++)
			crumbVal[i] = lastRec[i];
		crumbKnown = (1U << (CrEnd - CrBase)) - 1;
	} else {
		traceOn = false;                           // something else uses these bytes on this EC: leave them alone
		IOLog(LOGP "EC RAM 0xF0-0xFA in use (0x%02x 0x%02x 0x%02x ...): sleep trace off\n", b[0xF0], b[0xF1], b[0xF2]);
	}
}

// IOPMrootDomain "PCITopLevel" (a PMTraceWorker that serializes as an array of names) -> pciName[bit]
bool SMC5920G::loadPciNames() {
	IOService *rd = getPMRootDomain();
	if (!rd)
		return false;
	OSObject *o = rd->copyProperty("PCITopLevel");
	if (!o)
		return false;
	OSSerialize *s = OSSerialize::withCapacity(1024);
	bool ok = s && o->serialize(s);
	uint32_t n = 0;
	if (ok) {
		const char *t = s->text();
		while (t && n < 32) {
			const char *p = t;
			while (*p && !(p[0] == '<' && p[1] == 's' && p[2] == 't' && p[3] == 'r' && p[4] == 'i' && p[5] == 'n' && p[6] == 'g'))
				p++;
			if (!*p)
				break;
			while (*p && *p != '>')
				p++;
			if (!*p)
				break;
			p++;
			size_t k = 0;
			while (*p && *p != '<') {
				if (k < sizeof(pciName[0]) - 1)
					pciName[n][k++] = *p;
				p++;
			}
			pciName[n][k] = 0;
			n++;
			t = p;
		}
	}
	OSSafeReleaseNULL(s);
	o->release();
	if (n)
		pciCount = n;
	return n != 0;
}

void SMC5920G::pciNames(uint32_t mask, char *out, size_t len) const {
	size_t w = 0;
	out[0] = 0;
	for (uint32_t bit = 0; bit < 32 && w + 12 < len; bit++) {
		if (!(mask & (1U << bit)))
			continue;
		if (w)
			out[w++] = ',';
		if (bit < pciCount && pciName[bit][0]) {
			for (size_t k = 0; pciName[bit][k] && w + 1 < len; k++)
				out[w++] = pciName[bit][k];
		} else {
			out[w++] = 'b'; out[w++] = 'i'; out[w++] = 't';
			if (bit >= 10) out[w++] = static_cast<char>('0' + bit / 10);
			out[w++] = static_cast<char>('0' + bit % 10);
		}
		out[w] = 0;
	}
	if (!w && len > 4) {
		out[0] = 'n'; out[1] = 'o'; out[2] = 'n'; out[3] = 'e'; out[4] = 0;
	}
}

void SMC5920G::publishLastRecord() {
	if (!lastValid) {
		setProperty("last-sleep", "no record (first boot with SMC5920G 1.5.2, or the EC lost power)");
		return;
	}
	static const char stageNames[8][48] = {"booted, no sleep after that", "1 WillSleep: sleep started",
		"2 platform sleep action: entering S3", "3 platform wake action: CPU back in the kernel",
		"4 WillPowerOn: wake started", "5 HasPoweredOn: every driver awake", "6 wake + 5 s: running",
		"7 wake + 60 s: wake complete"};
	uint8_t st = lastRec[CrStage - CrBase];
	uint32_t pci = static_cast<uint32_t>(lastRec[CrPci0 - CrBase]) | (static_cast<uint32_t>(lastRec[CrPci1 - CrBase]) << 8) |
		(static_cast<uint32_t>(lastRec[CrPci2 - CrBase]) << 16) | (static_cast<uint32_t>(lastRec[CrPci3 - CrBase]) << 24);
	char names[256];
	pciNames(pci, names, sizeof(names));
	OSDictionary *dict = OSDictionary::withCapacity(10);
	if (dict) {
		static const char numKey[7][20] = {"sleeps", "stage", "pm-phase", "loginwindow-phase", "pci-busy", "tsc-class", "wakes"};
		uint32_t numVal[7] = {lastRec[CrSleeps - CrBase], st, lastRec[CrPhase - CrBase], lastRec[CrLogin - CrBase], pci,
			lastRec[CrTsc - CrBase], lastRec[CrWakes - CrBase]};
		for (size_t i = 0; i < 7; i++) {
			OSNumber *n = OSNumber::withNumber(static_cast<unsigned long long>(numVal[i]), 32);
			if (n) { dict->setObject(numKey[i], n); n->release(); }
		}
		OSString *sn = OSString::withCString(st < 8 ? stageNames[st] : "unknown");
		if (sn) { dict->setObject("stage-name", sn); sn->release(); }
		OSString *pn = OSString::withCString(names);
		if (pn) { dict->setObject("pci-busy-names", pn); pn->release(); }
		static const char monKey[4][20] = {"sata-state", "sata-stall-sec", "alive-sec", "gpu-state"};
		for (size_t i = 0; i < 4; i++) {
			OSNumber *n = OSNumber::withNumber(static_cast<unsigned long long>(lastRec[CrSata - CrBase + i]), 32);
			if (n) { dict->setObject(monKey[i], n); n->release(); }
		}
		setProperty("last-sleep", dict);
		dict->release();
	}
	if (!lastNamed)
		IOLog(LOGP "last sleep record: sleep #%u, wake #%u, stage %u (%s), PM phase 0x%02x, busy PCI 0x%08x (%s), "
			  "SATA 0x%02x (longest stall %u s), kernel alive %u s after the wake started, GPU %u\n",
			  lastRec[CrSleeps - CrBase], lastRec[CrWakes - CrBase], st, st < 8 ? stageNames[st] : "unknown",
			  lastRec[CrPhase - CrBase], pci, names, lastRec[CrSata - CrBase], lastRec[CrStall - CrBase],
			  lastRec[CrAlive - CrBase], lastRec[CrGpu - CrBase]);
	lastNamed = pciCount != 0;
}

// IOPMrootDomain trace point handler: called on the PM work loop at every phase change and every top-level PCI device
// power change during sleep and wake. word = phase << 24 | loginwindow phase << 16.
void SMC5920G::traceHandler(void *target, uint32_t pciBusy, uint32_t word) {
	auto that = static_cast<SMC5920G *>(target);
	if (!that)
		return;
	that->tracePci = pciBusy;
	that->tracePhase = word;
	that->crumb(CrPhase, static_cast<uint8_t>(word >> 24));
	that->crumb(CrLogin, static_cast<uint8_t>(word >> 16));
	for (uint32_t i = 0; i < 4; i++)
		that->crumb(static_cast<uint8_t>(CrPci0 + i), static_cast<uint8_t>(pciBusy >> (8 * i)));
}

IOReturn SMC5920G::pmHandler(void *target, void *refCon, UInt32 messageType, IOService *provider,
							 void *messageArgument, vm_size_t argSize) {
	auto that = static_cast<SMC5920G *>(target);
	if (that) {
		switch (messageType) {
			case kIOMessageSystemWillSleep:    that->willSleep(); break;
			case kIOMessageSystemWillPowerOn:  that->willPowerOn(); break;
			case kIOMessageSystemHasPoweredOn: that->hasPoweredOn(); break;
			default: break;
		}
	}
	// Only kIOMessageSystemWillSleep / kIOMessageCanSystemSleep carry an IOPowerStateChangeNotification that waits for an
	// answer. Priority clients also get halt/restart messages whose argument is a plain number (platformHaltRestartApplier):
	// never write through it.
	if (messageArgument && (messageType == kIOMessageSystemWillSleep || messageType == kIOMessageCanSystemSleep))
		static_cast<IOPowerStateChangeNotification *>(messageArgument)->returnValue = 0;   // ready now, no wait
	return kIOReturnSuccess;
}

// Sleep: stop polling inside the gate (waits for a tick that is running), hand a forced fan back to the firmware.
void SMC5920G::willSleep() {
	if (lateDone && !pciCount)
		loadPciNames();
	btBeforeSleep = btFix && (btHciPresent() || btUsbPresent());
	btRadioBeforeSleep = btFix && (btOffTicks || (radioBits >= 0 && (radioBits & 2)));   // 1.5.8
	{
		char st[112];
		btDescribe(st, sizeof(st), btUsbPresent(), btHciPresent());
		IOLog(LOGP "sleep: Bluetooth %s\n", st);
	}
	if (workloop)
		workloop->runAction([](OSObject *o, void *, void *, void *, void *) -> IOReturn {
			auto t = OSDynamicCast(SMC5920G, o);
			if (!t)
				return kIOReturnSuccess;
			if (t->btOffTicks) {                       // 1.5.8: never sleep in the middle of a module power-cycle
				t->btOffTicks = 0;
				t->setRadio(1, true);
			}
			t->logPower("before sleep");
			if (t->hasOdcm && t->odcmMask) {           // 1.5.29: full speed into the sleep (see the header)
				t->odcmWant = 0;
				t->guardStage = 0;
				t->guardLvl = 0;                       // 1.5.46
				t->guardLvlOn = 0;                     // 1.5.48: readCoreTemp below writes 0 to every core
				t->guardEcHeld = false;
				t->guardCoolN = 0;
				mp_rendezvous_no_intrs(readCoreTemp, t);
				IOLog(LOGP "sleep: clock modulation released\n");
			}
			t->asleep = true;
			t->resumeFallback = false;
			t->woke = false;
			if (t->timer)
				t->timer->cancelTimeout();
			if (t->fanEc && t->fanForced) {
				uint32_t got = 0, home = t->fanAuto;
				if (home == 0 && (t->fanEc60 & 0x20))
					home = 1;
				if (home >= 1 && home <= 4)
					t->fanCall("FANL", home, true, got);
				else
					t->fanCall("FANA", 0, false, got);
				t->fanForced = false;
			}
			t->fanVerifyAt = 0;                    // 1.5.47: no read-back of a pre-sleep write after the wake
			t->guardFanDue = false;                // review of 1.5.48: no pre-sleep floor write in the first tick after
			t->fanSlowTick = 0;                    // the wake (the guard takes the floor again if it is still needed)
			t->idleOn = false;                     // 1.5.35: the idle curve starts over after the wake
			t->idleSince = 0;
#ifndef SMC5920G_LEO
			t->gpuFresh = true;                    // 1.5.36: the GPU guard starts over 30 s after the wake
			t->gpuSlowTicks = 0;
			if (t->gpuFbCall)                      // never wait here on a send that is already running
				thread_call_cancel(t->gpuFbCall);
#endif
			t->prevValid = false;
			t->prevHpet = 0;
			return kIOReturnSuccess;
		}, this);
	monRun = false;
	if (monTimer)
		monTimer->cancelTimeout();
	sleeps++;
	crumb(CrMagic, CrumbMagic);
	crumb(CrSleeps, static_cast<uint8_t>(sleeps));
	crumb(CrTsc, 0);
	crumb(CrStall, 0);
	crumb(CrAlive, 0);
	crumb(CrGpu, 0);
	crumb(CrSata, sataState());
	setStage(1);
	sataLog("sleep");
	if (pataCfg) {                                 // 1.5.54: what the ATA driver runs with, right before sleep
		for (uint32_t i = 0; i < 24; i++)
			pataSleep[i] = pataCfg[0x40 + i];
		pataHave = pataSleep[1] != 0xFF;
	}
	IOLog(LOGP "sleep #%u: polling stopped%s\n", sleeps, pm2Dead ? " (EC trace port not answering)" : "");
}

// Wake started (drivers not yet powered on). Polling stays off; a fallback resumes it if HasPoweredOn never comes.
void SMC5920G::willPowerOn() {
	setStage(4);
	if (wdSec)
		wdArmed = true;
	if (monTimer) {
		monAge = 0;
		stallSec = stallMax = lastPend = 0;
		isStuckSec = phyDownSec = lastIs = 0;
		monRun = true;
		monTimer->setTimeoutMS(1000);
	}
	if (workloop)
		workloop->runAction([](OSObject *o, void *, void *, void *, void *) -> IOReturn {
			auto t = OSDynamicCast(SMC5920G, o);
			if (t && t->asleep && t->timer) {
				t->resumeFallback = true;
				t->timer->setTimeoutMS(30000);
			}
			return kIOReturnSuccess;
		}, this);
}

// Every driver is awake: resume polling 3 s later (EC, ACPI and the platform plugin settle first).
void SMC5920G::hasPoweredOn() {
	setStage(5);
	if (workloop)
		workloop->runAction([](OSObject *o, void *, void *, void *, void *) -> IOReturn {
			auto t = OSDynamicCast(SMC5920G, o);
			if (!t || !t->asleep)
				return kIOReturnSuccess;
			t->asleep = false;
			t->resumeFallback = false;
			t->woke = true;
			t->wakeAge = 0;
			t->radioBits = -1;                         // SMC8730G: read the radios once after a wake
			t->powerLogIn = 1;
			t->lidSent = -1;                           // compare the pin with what OS X believes again
			t->lidNow = true;
			if (t->timer)
				t->timer->setTimeoutMS(3000);
			return kIOReturnSuccess;
		}, this);
	IOLog(LOGP "wake #%u: drivers awake, polling resumes in 3 s\n", wakes);
}

// 1.5.7: is a Bluetooth HCI controller registered (Apple's USB transport class or any subclass)?
bool SMC5920G::btHciPresent() {
	OSDictionary *m = IOService::serviceMatching("IOBluetoothHCIController");
	if (!m)
		return false;
	OSIterator *it = IOService::getMatchingServices(m);
	m->release();
	if (!it)
		return false;
	bool any = it->getNextObject() != nullptr;
	it->release();
	return any;
}

// 1.5.8: is the Bluetooth module on the USB bus (device class 0xE0, or a Broadcom / Dell wireless vendor device)?
bool SMC5920G::btUsbPresent() {
	static const char cls[2][20] = {"IOUSBHostDevice", "IOUSBDevice"};
	static const char kClass[16] = "bDeviceClass", kVendor[12] = "idVendor", kProduct[12] = "idProduct";
	for (uint32_t c = 0; c < 2; c++) {
		OSDictionary *m = IOService::serviceMatching(cls[c]);
		if (!m)
			continue;
		OSIterator *it = IOService::getMatchingServices(m);
		m->release();
		if (!it)
			continue;
		bool any = false;
		while (OSObject *o = it->getNextObject()) {
			IORegistryEntry *e = OSDynamicCast(IORegistryEntry, o);
			if (!e)
				continue;
			OSNumber *dc = OSDynamicCast(OSNumber, e->getProperty(kClass));
			OSNumber *vn = OSDynamicCast(OSNumber, e->getProperty(kVendor));
			OSNumber *pn = OSDynamicCast(OSNumber, e->getProperty(kProduct));
			uint32_t d = dc ? dc->unsigned32BitValue() : 0, v = vn ? vn->unsigned32BitValue() : 0;
			uint32_t pr = pn ? pn->unsigned32BitValue() : 0;
			if (d == 0xE0 || (v == 0x0A5C && (pr & 0xFF00) == 0x2100) || (v == 0x413C && (pr & 0xFF00) == 0x8100)) {
				any = true;
				break;
			}
		}
		it->release();
		if (any)
			return true;
	}
	return false;
}

void SMC5920G::btDescribe(char *buf, size_t n, bool usb, bool hci) {
	snprintf(buf, n, "EC radio %s, EC 0x60 = %02x, USB module %s, HCI controller %s",
			 radioBits < 0 ? "unknown" : (radioBits & 2) ? "on" : "off", gateByte & 0xFF, usb ? "present" : "MISSING",
			 hci ? "present" : "MISSING");
}

// 1.5.8: long power-cycle on the timer: radio off now, on again 3 ticks later (btTick).
void SMC5920G::btCycleStart(const char *why) {
	if (btOffTicks || asleep)
		return;
	btCycles++;
	radioCycles[1]++;
	setProperty("bt-radio-cycles", static_cast<unsigned long long>(radioCycles[1]), 32);
	IOLog(LOGP "Bluetooth: %s: module power-cycle %u (radio off 3 s)\n", why, btCycles);
	if (setRadio(1, false))
		btOffTicks = 3;
	else
		cycleRadio(1);                                 // RFST failed: the short ACPI cycle
	radioBits = -1;
}

// every tick: finish a running cycle; outside the wake window, watch for a module that vanished with the radio on.
void SMC5920G::btTick() {
	if (!btFix || asleep)
		return;
	if (btOffTicks) {
		if (--btOffTicks == 0) {
			bool ok = setRadio(1, true);
			radioBits = -1;
			IOLog(LOGP "Bluetooth: module power-cycle %u: radio back on (%s)\n", btCycles, ok ? "ok" : "ACPI error");
		}
		return;
	}
	if ((ticks % 5) != 0)
		return;
	bool usb = btUsbPresent();
	if (usb) {
		if (btEpisode && btMissTicks)
			IOLog(LOGP "Bluetooth: module back on USB after %u power-cycle%s\n", btEpisode, btEpisode > 1 ? "s" : "");
		btSeen = true;
		btMissTicks = 0;
		btEpisode = 0;
		return;
	}
	if (woke || !btSeen || radioBits < 0 || !(radioBits & 2)) {
		btMissTicks = 0;
		return;
	}
	btMissTicks += 5;
	if (btMissTicks < 20 || btEpisode >= 2)
		return;
	btEpisode++;
	btMissTicks = 0;
	char st[112];
	btDescribe(st, sizeof(st), false, btHciPresent());
	setProperty("bt-state", st);
	btCycleStart("radio on but the module is not on USB for 20 s");
}

// 1.5.8: wake + ~8 s (step 0), then + ~22 / 38 / 54 s (steps 1-3). See the header.
void SMC5920G::btWakeCheck(uint32_t step) {
	char buf[200], st[112];
	if (!btFix)
		return;
	if (step == 0) {
		btWakeCycles = 0;
		btWakeDone = false;
		btMissTicks = 0;
		btEpisode = 0;
	}
	if (btWakeDone || btOffTicks)
		return;
	radioBits = -1;
	pollRadios();
	bool usb = btUsbPresent(), hci = btHciPresent();
	bool radioOn = radioBits >= 0 && (radioBits & 2);
	btDescribe(st, sizeof(st), usb, hci);
	setProperty("bt-state", st);
	if (!btRadioBeforeSleep && !btBeforeSleep) {
		snprintf(buf, sizeof(buf), "wake #%u: Bluetooth was off before the sleep, left alone (%s)", wakes, st);
		btWakeDone = true;
	} else if (!radioOn && radioBits >= 0) {
		bool ok = setRadio(1, true);
		radioBits = -1;
		snprintf(buf, sizeof(buf), "wake #%u step %u: Bluetooth was on before the sleep, EC has it off: switched on (%s; %s)",
				 wakes, step, ok ? "ok" : "ACPI error", st);
	} else if (step == 0 && btAlways) {
		snprintf(buf, sizeof(buf), "wake #%u: Bluetooth on before the sleep: power-cycling the module (%s)", wakes, st);
		btWakeCycles++;
		btCycleStart("after the wake");
	} else if (usb && hci) {
		snprintf(buf, sizeof(buf), "wake #%u step %u: Bluetooth module and controller present%s (%s)", wakes, step,
				 btWakeCycles ? " after the power-cycle" : "", st);
		btWakeDone = true;
	} else if (btWakeCycles >= 3) {
		snprintf(buf, sizeof(buf), "wake #%u step %u: Bluetooth still not back after %u power-cycles, giving up (%s)", wakes,
				 step, btWakeCycles, st);
		btWakeDone = true;
	} else {
		snprintf(buf, sizeof(buf), "wake #%u step %u: Bluetooth not back, power-cycling the module (%s)", wakes, step, st);
		btWakeCycles++;
		btCycleStart(usb ? "module on USB but no HCI controller" : "module not on USB after the wake");
	}
	setProperty("bt-wake", buf);
	IOLog(LOGP "%s\n", buf);
}

// wake + 5 s, on the timer: everything runs again.
void SMC5920G::afterWake() {
	wdArmed = false;
	setStage(6);
	sataLog("wake");
	pataLog("wake");                               // 1.5.54
	if (sataCfg) {
		publishPcs();
		IOLog(LOGP "wake #%u: SATA PCS %04x at the platform wake action (boot %04x)%s, MAP %04x\n", wakes,
			  static_cast<unsigned>(pcsWake), pcsBoot, pcsRestored ? ", port enables restored" : "",
			  static_cast<unsigned>(mapWake));
	}
	int64_t sk = measureTscSkew();
	uint64_t a = static_cast<uint64_t>(sk < 0 ? -sk : sk);
	crumb(CrTsc, tscCpus < 2 ? 0 : a < 2500 ? 1 : a < 2500000 ? 2 : 3);
	setProperty("tsc-skew-wake", static_cast<unsigned long long>(sk), 64);
	if (idaEngage) {
		idaWakeFix = 0;
		mp_rendezvous_no_intrs(idaFix, this);
		if (idaWakeFix)
			IOLog(LOGP "wake #%u: IA32_PERF_CTL IDA disengage bit set again by the firmware (cores mask 0x%x), cleared\n",
				  wakes, idaWakeFix);
	}
	setProperty("wake-count", static_cast<unsigned long long>(wakes), 32);
	hibAfterWake();                                // 1.5.56
	ledState = -1;                                 // S3 resets the card's GPIO: drive the LED again
	IOLog(LOGP "wake #%u: running, TSC core 1 - core 0 = %lld cycles\n", wakes, static_cast<long long>(sk));
}

void SMC5920G::tscCount(void *arg) {
	__sync_fetch_and_add(&static_cast<SMC5920G *>(arg)->tscCpus, 1U);
}

// Both cores leave a shared spin barrier together and read the TSC: the difference is the TSC offset between them
// (within ~100 cycles of exit jitter).
void SMC5920G::tscProbe(void *arg) {
	auto t = static_cast<SMC5920G *>(arg);
	int cpu = cpu_number();
	__sync_fetch_and_add(&t->tscArrive, 1U);
	for (uint32_t n = 0; t->tscArrive < t->tscNeed && n < 50000000; n++)
		asm volatile ("pause");
	uint64_t v = rdtsc64();
	if (cpu >= 0 && cpu < static_cast<int>(MaxCpu))
		t->tscSample[cpu] = v;
}

int64_t SMC5920G::measureTscSkew() {
	tscCpus = 0;
	mp_rendezvous_no_intrs(tscCount, this);
	if (tscCpus < 2)
		return 0;
	int64_t best = 0;
	bool have = false;
	for (int r = 0; r < 5; r++) {
		tscArrive = 0;
		tscNeed = tscCpus;
		tscSample[0] = tscSample[1] = 0;
		mp_rendezvous_no_intrs(tscProbe, this);
		if (!tscSample[0] || !tscSample[1])
			continue;
		int64_t d = static_cast<int64_t>(tscSample[1] - tscSample[0]);
		int64_t ad = d < 0 ? -d : d, ab = best < 0 ? -best : best;
		if (!have || ad < ab) {
			best = d;
			have = true;
		}
	}
	return best;
}

// The BIOS resume path may write IA32_PERF_CTL with bit 32 (IDA disengage) set again.
void SMC5920G::idaFix(void *arg) {
	auto t = static_cast<SMC5920G *>(arg);
	int cpu = cpu_number();
	if (cpu < 0 || cpu >= static_cast<int>(MaxCpu))
		return;
	uint32_t lo = 0, hi = 0;
	if (rdmsr_carefully(0x1A0, &lo, &hi) != 0 || (hi & (1U << 6)))
		return;                                    // IDA disabled in IA32_MISC_ENABLE: nothing to engage
	if (rdmsr_carefully(0x199, &lo, &hi) != 0 || !(hi & 1U))
		return;
	wrmsr64(0x199, rdmsr64(0x199) & ~(1ULL << 32));
	__sync_fetch_and_or(&t->idaWakeFix, 1U << cpu);
}

// HPET (ICH8M, 0xFED00000): GCAP_ID vendor 0x8086 and a sane COUNTER_CLK_PERIOD, else no TSC rate check.
void SMC5920G::setupHpet() {
	IODeviceMemory *m = IODeviceMemory::withRange(0xFED00000ULL, 0x400);
	if (!m)
		return;
	hpetMap = m->map(kIOMapInhibitCache);
	m->release();
	if (!hpetMap)
		return;
	hpet = reinterpret_cast<volatile uint32_t *>(hpetMap->getVirtualAddress());
	uint32_t cap = hpet ? hpet[0] : 0, per = hpet ? hpet[1] : 0;
	if ((cap >> 16) != 0x8086 || per < 10000000U || per > 100000000U) {
		hpet = nullptr;
		hpetMap->release();
		hpetMap = nullptr;
		setProperty("tsc-hpet-khz", "no HPET at 0xFED00000");
		return;
	}
	hpetFs = per;
	uint32_t r[4];
	cpuid4(5, r);                                  // MONITOR/MWAIT leaf: EDX = sub-states per C-state (C0..C7, 4 bits each)
	setProperty("cpuid5-mwait-substates", static_cast<unsigned long long>(r[3]), 32);
}

// TSC ticks per HPET millisecond over the last second (HPET main counter, low 32 bits: wraps after 300 s).
void SMC5920G::hpetSample() {
	if (!hpet || !(hpet[4] & 1)) {                 // GEN_CONF ENABLE_CNF: counter not running
		prevHpet = 0;
		return;
	}
	boolean_t ints = ml_set_interrupts_enabled(false);
	uint64_t lt0 = mach_absolute_time();           // 1.5.40
	uint32_t lo = hpet[0x3C];
	uint64_t tsc = rdtsc64();
	uint64_t lt1 = mach_absolute_time();
	ml_set_interrupts_enabled(ints);
	latIrq(lt0, lt1);
	if (prevHpet) {
		uint64_t dH = static_cast<uint32_t>(lo - static_cast<uint32_t>(prevHpet));
		uint64_t ns = dH * hpetFs / 1000000ULL;
		uint64_t dT = tsc - prevHpetTsc;
		if (ns >= 100000000ULL && ns <= 20000000000ULL && tsc > prevHpetTsc) {
			tscHpetKHz = static_cast<uint32_t>(dT * 1000000ULL / ns);
			setProperty("tsc-hpet-khz", static_cast<unsigned long long>(tscHpetKHz), 32);
			if (nomKHz)                            // 1.5.18: share of the second the TSC was running (not in C3 / C4)
				pubNum(12, "tsc-running-pct", static_cast<uint64_t>(tscHpetKHz) * 100ULL / nomKHz, 32);
		}
	}
	prevHpet = 0x100000000ULL | lo;                // bit 32: valid
	prevHpetTsc = tsc;
	// 1.5.9: HPET timers 0-2: configuration (0x100 + 0x20 n) and comparator (0x108 + 0x20 n), read only
	uint32_t conf[3], cmp[3];
	for (int i = 0; i < 3; i++) {
		conf[i] = hpet[0x40 + 8 * i];
		cmp[i] = hpet[0x42 + 8 * i];
		if (hpetSamples && cmp[i] != hpetCmpPrev[i])
			hpetCmpMoves[i]++;
		hpetCmpPrev[i] = cmp[i];
	}
	hpetSamples++;
	if ((hpetSamples & 3) == 1) {
		char b[160];
		snprintf(b, sizeof(b), "gen %x; t0 conf %x moved %u; t1 conf %x moved %u; t2 conf %x moved %u; of %u samples",
			hpet[4], conf[0], hpetCmpMoves[0], conf[1], hpetCmpMoves[1], conf[2], hpetCmpMoves[2], hpetSamples);
		setProperty("hpet-timers", b);
	}
}

// The wake watchdog's panic (only with boot-arg smc5920g-wakewd): everything the trace knows, on screen.
void SMC5920G::wakePanic(const char *why) {
	char names[200];
	pciNames(tracePci, names, sizeof(names));
	uint32_t r[9] {};
	if (abar) {
		static const uint16_t off[9] = {0x118, 0x120, 0x128, 0x12C, 0x130, 0x110, 0x134, 0x138, 0x04};
		for (size_t i = 0; i < 9; i++)
			r[i] = abar[off[i] >> 2];
	}
	(panic)(LOGP "wake watchdog: %s, wake #%u, %u s after the wake started, stage %u. PM trace phase 0x%02x "
		  "(0x21 = drivers waking), PCI devices still changing power: 0x%08x (%s). SATA port 0: CMD %08x TFD %08x "
		  "SSTS %08x SCTL %08x SERR %08x IS %08x SACT %08x CI %08x GHC %08x, same commands outstanding for %u s, "
		  "IS stuck %u s, PHY down %u s. PCS boot %04x wake %04x (restored %u), MAP boot %04x wake %04x. "
		  "GPU state %u. Boot-arg smc5920g-wakewd=%u enables this panic; remove it to disable.\n",
		  why, wakes, static_cast<unsigned>(monAge), static_cast<unsigned>(curStage),
		  static_cast<unsigned>(tracePhase >> 24), static_cast<unsigned>(tracePci), names, r[0], r[1], r[2], r[3], r[4],
		  r[5], r[6], r[7], r[8], stallSec, isStuckSec, phyDownSec, pcsBoot, static_cast<unsigned>(pcsWake),
		  static_cast<unsigned>(pcsRestored), mapBoot, static_cast<unsigned>(mapWake), static_cast<unsigned>(gpuState()), wdSec);
}

void SMC5920G::setStage(uint8_t st) {
	curStage = st;
	crumb(CrStage, st);
}

// ICH8M AHCI (8086, class 01 06 01) BAR5 = ABAR. Read only: host + port 0 registers.
void SMC5920G::findSata() {
	if (abar || sataTries >= 10)
		return;
	sataTries++;
	OSDictionary *match = serviceMatching("IOPCIDevice");
	if (!match)
		return;
	OSIterator *it = getMatchingServices(match);
	match->release();
	if (!it)
		return;
	while (OSObject *obj = it->getNextObject()) {
		IOService *pci = OSDynamicCast(IOService, obj);
		if (!pci)
			continue;
		OSData *ven = OSDynamicCast(OSData, pci->getProperty("vendor-id"));
		OSData *cls = OSDynamicCast(OSData, pci->getProperty("class-code"));
		if (!ven || !cls || ven->getLength() < 2 || cls->getLength() < 4)
			continue;
		uint16_t vid = *static_cast<const uint16_t *>(ven->getBytesNoCopy());
		uint32_t cc = *static_cast<const uint32_t *>(cls->getBytesNoCopy());
		if (vid != 0x8086 || (cc & 0xFFFFFF) != 0x010601)
			continue;
		IODeviceMemory *bar = nullptr;
		for (UInt32 i = 0; i < pci->getDeviceMemoryCount(); i++) {
			IODeviceMemory *m = pci->getDeviceMemoryWithIndex(i);
			if (m && (m->getTag() & 0xFF) == 0x24) {
				bar = m;
				break;
			}
		}
		if (!bar || bar->getLength() < 0x180)
			continue;
		IODeviceMemory *sub = IODeviceMemory::withSubRange(bar, 0, 0x180);
		if (!sub)
			continue;
		IOMemoryMap *map = sub->map(kIOMapInhibitCache);
		sub->release();
		if (!map)
			continue;
		sataMap = map;
		abar = reinterpret_cast<volatile uint32_t *>(map->getVirtualAddress());
		setProperty("sata-abar", static_cast<unsigned long long>(bar->getPhysicalAddress()), 64);
		break;
	}
	it->release();
}

uint8_t SMC5920G::sataState() {
	if (!abar)
		return 0;
	uint32_t cmd = abar[0x118 >> 2], tfd = abar[0x120 >> 2], ssts = abar[0x128 >> 2];
	uint32_t pend = abar[0x134 >> 2] | abar[0x138 >> 2];
	if (cmd == 0xFFFFFFFF && ssts == 0xFFFFFFFF)
		return 0xFF;
	uint8_t s = 0;
	if ((ssts & 0xF) == 3)
		s |= 0x01;
	uint32_t ipm = (ssts >> 8) & 0xF;
	s |= static_cast<uint8_t>((ipm == 1 ? 1 : ipm == 2 ? 2 : ipm == 6 ? 3 : 0) << 1);
	if (tfd & 0x80) s |= 0x08;
	if (tfd & 0x08) s |= 0x10;
	if (tfd & 0x01) s |= 0x20;
	if (pend) s |= 0x40;
	if ((cmd & 0x1) && (cmd & 0x8000)) s |= 0x80;
	return s;
}

void SMC5920G::sataLog(const char *tag) {
	if (!abar)
		return;
	uint32_t cmd = abar[0x118 >> 2], tfd = abar[0x120 >> 2], ssts = abar[0x128 >> 2], sctl = abar[0x12C >> 2];
	uint32_t serr = abar[0x130 >> 2], is = abar[0x110 >> 2], sact = abar[0x134 >> 2], ci = abar[0x138 >> 2];
	char buf[200];
	snprintf(buf, sizeof(buf), "CMD %08x TFD %08x SSTS %08x SCTL %08x SERR %08x IS %08x SACT %08x CI %08x, host LPM %s",
			 cmd, tfd, ssts, sctl, serr, is, sact, ci, (cmd & (1U << 26)) ? "on (PxCMD.ALPE)" : "off");
	char key[24];
	snprintf(key, sizeof(key), "sata-%s", tag);
	setProperty(key, buf);
	IOLog(LOGP "SATA port 0 (%s): %s\n", tag, buf);
}

uint8_t SMC5920G::gpuState() const {
	if (!gpuMmio)
		return 0;
	uint32_t v = gpuMmio[0];
	return v == 0xFFFFFFFF ? 1 : v == gpuBoot0 ? 2 : 3;
}

// 1.5.3: SATA D31:F2 configuration space through PCI Express MMIO config (MCFG base 0xE0000000, bus 0): read PCS
// (0x92) / MAP (0x90) at boot. Mapped only if vendor 8086 and class 01 06 01 are where they should be.
void SMC5920G::setupSataCfg() {
	IODeviceMemory *m = IODeviceMemory::withRange(0xE0000000ULL + (31U << 15) + (2U << 12), 0x100);
	if (!m)
		return;
	sataCfgMap = m->map(kIOMapInhibitCache);
	m->release();
	if (!sataCfgMap)
		return;
	sataCfg = reinterpret_cast<volatile uint8_t *>(sataCfgMap->getVirtualAddress());
	uint32_t id = *reinterpret_cast<volatile uint32_t *>(sataCfg);
	uint32_t cc = *reinterpret_cast<volatile uint32_t *>(sataCfg + 8) >> 8;
	if ((id & 0xFFFF) != 0x8086 || cc != 0x010601) {
		IOLog(LOGP "SATA config space at MCFG 0xE00FA000 is not the ICH8M AHCI (id %08x class %06x): PCS check off\n", id, cc);
		sataCfg = nullptr;
		sataCfgMap->release();
		sataCfgMap = nullptr;
		return;
	}
	pcsBoot = *reinterpret_cast<volatile uint16_t *>(sataCfg + 0x92);
	mapBoot = *reinterpret_cast<volatile uint16_t *>(sataCfg + 0x90);
	publishPcs();
}

// IOPlatformWakeAction (boot CPU, right after S3, before any driver wakes): no IOLog here.
void SMC5920G::sataPcsWake() {
	if (!sataCfg)
		return;
	volatile uint16_t *pcs = reinterpret_cast<volatile uint16_t *>(sataCfg + 0x92);
	uint16_t v = *pcs;
	pcsWake = v;
	mapWake = *reinterpret_cast<volatile uint16_t *>(sataCfg + 0x90);
	pcsWakeSeen++;
	uint16_t want = pcsBoot & 0x3F;                // only the port enables the BIOS set at boot
	if (v != 0xFFFF && want && (v & want) != want && (mapWake & 0xC0) == (mapBoot & 0xC0)) {
		*pcs = static_cast<uint16_t>(v | want);
		pcsRestored++;
	}
}

// 1.5.54: ICH8M PATA D31:F1 config space (see the header)
void SMC5920G::setupPataCfg() {
	IODeviceMemory *m = IODeviceMemory::withRange(0xE0000000ULL + (31U << 15) + (1U << 12), 0x100);
	if (!m)
		return;
	pataCfgMap = m->map(kIOMapInhibitCache);
	m->release();
	if (!pataCfgMap)
		return;
	pataCfg = reinterpret_cast<volatile uint8_t *>(pataCfgMap->getVirtualAddress());
	uint32_t id = *reinterpret_cast<volatile uint32_t *>(pataCfg);
	uint32_t cc = *reinterpret_cast<volatile uint32_t *>(pataCfg + 8) >> 16;
	if ((id & 0xFFFF) != 0x8086 || cc != 0x0101) {
		IOLog(LOGP "PATA config space at MCFG 0xE00F9000 is not an Intel IDE function (id %08x class %04x): PATA check off\n",
			  id, cc);
		pataCfg = nullptr;
		pataCfgMap->release();
		pataCfgMap = nullptr;
		return;
	}
	char flag[8];
	pataOn = version_major >= 10 && version_major <= 14 && cfg("PataRestore", 1) != 0 &&
		!PE_parse_boot_argn("-smc5920g-nopatarestore", flag, sizeof(flag));
	pataLog("boot");
}

// IOPlatformWakeAction (boot CPU, right after S3, before any driver wakes): no IOLog here.
void SMC5920G::pataWakeAction() {
	if (!pataCfg)
		return;
	pataOutWake = wakes;
	pataOut = 0;
	if (!pataHave)
		return;
	pataWakeN++;
	for (uint32_t i = 0; i < 24; i++)
		pataWake[i] = pataCfg[0x40 + i];
	if (pataWake[1] == 0xFF && pataWake[0] == 0xFF) {
		pataOut = 2;
		return;                                    // function not answering: leave it alone
	}
	static const uint8_t regs[][2] = {{0x40, 2}, {0x42, 2}, {0x44, 1}, {0x48, 1}, {0x4A, 2}, {0x54, 4}};
	bool diff = false;
	for (auto &r : regs)
		for (uint32_t j = 0; j < r[1]; j++)
			diff = diff || pataWake[r[0] - 0x40 + j] != pataSleep[r[0] - 0x40 + j];
	if (!diff) {
		pataOut = 1;
		return;
	}
	pataDiff++;
	if (!pataOn) {
		pataOut = 3;
		return;
	}
	for (auto &r : regs) {
		uint32_t o = r[0] - 0x40;
		if (r[1] == 1)
			pataCfg[r[0]] = pataSleep[o];
		else if (r[1] == 2)
			*reinterpret_cast<volatile uint16_t *>(pataCfg + r[0]) =
				static_cast<uint16_t>(pataSleep[o] | (pataSleep[o + 1] << 8));
		else
			*reinterpret_cast<volatile uint32_t *>(pataCfg + r[0]) = static_cast<uint32_t>(pataSleep[o]) |
				(static_cast<uint32_t>(pataSleep[o + 1]) << 8) | (static_cast<uint32_t>(pataSleep[o + 2]) << 16) |
				(static_cast<uint32_t>(pataSleep[o + 3]) << 24);
	}
	pataRestored++;
	pataOut = 4;
}

void SMC5920G::pataLog(const char *when) {
	if (!pataCfg)
		return;
	char a[24 * 3 + 1], b[24 * 3 + 1], t[240];
	for (uint32_t i = 0; i < 24; i++) {
		snprintf(a + i * 3, 4, "%02x ", pataSleep[i]);
		snprintf(b + i * 3, 4, "%02x ", strcmp(when, "boot") == 0 ? pataCfg[0x40 + i] : pataWake[i]);
	}
	a[24 * 3 - 1] = b[24 * 3 - 1] = 0;
	if (strcmp(when, "boot") == 0) {
		snprintf(t, sizeof(t), "boot %s; restore %s", b, pataOn ? "on (Darwin 10-14)" : "off (log only)");
		IOLog(LOGP "PATA 0x40-0x57 at boot: %s (restore at wake %s)\n", b, pataOn ? "on" : "off");
	} else {
		snprintf(t, sizeof(t), "sleep %s; wake %s; %u wakes, %u differed, %u restored", a, b,
				 static_cast<unsigned>(pataWakeN), static_cast<unsigned>(pataDiff), static_cast<unsigned>(pataRestored));
		IOLog(LOGP "wake #%u: PATA 0x40-0x57 at sleep %s, at the platform wake action %s%s\n", wakes, a, b,
			  pataOutWake != wakes ? " (wake action did not run this wake)" : pataOut == 0 ? " (no sleep snapshot)" :
			  pataOut == 1 ? " (same)" : pataOut == 2 ? " (function not answering, left alone)" :
			  pataOut == 3 ? " (different, restore off)" : " -> sleep values put back");
	}
	setProperty("pata-timing", t);
}

void SMC5920G::publishPcs() {
	char b[120];
	snprintf(b, sizeof(b), "PCS boot %04x, last wake %04x (%u wakes seen, port enables restored %u times); MAP boot %04x, "
			 "last wake %04x", pcsBoot, static_cast<unsigned>(pcsWake), static_cast<unsigned>(pcsWakeSeen),
			 static_cast<unsigned>(pcsRestored), mapBoot, static_cast<unsigned>(mapWake));
	setProperty("sata-pcs", b);
}

// Once a second from WillPowerOn, on its own work loop (independent of the 1 s sensor timer, which only restarts 3 s
// after HasPoweredOn): only MMIO reads and port-2 trace writes, no ACPI.
void SMC5920G::monFired() {
	if (!monRun)
		return;
	uint32_t age = ++monAge;
	crumb(CrAlive, static_cast<uint8_t>(age > 255 ? 255 : age));
	crumb(CrSata, sataState());
	uint32_t pend = abar ? (abar[0x134 >> 2] | abar[0x138 >> 2]) : 0;
	if (pend && pend != 0xFFFFFFFF && pend == lastPend) {
		if (stallSec < 255)
			stallSec++;
	} else {
		stallSec = 0;
	}
	lastPend = pend;
	if (stallSec > stallMax) {
		stallMax = stallSec;
		crumb(CrStall, static_cast<uint8_t>(stallMax));
	}
	uint32_t isv = abar ? abar[0x110 >> 2] : 0, ssts = abar ? abar[0x128 >> 2] : 0;
	if (isv && isv != 0xFFFFFFFF && isv == lastIs) {
		if (isStuckSec < 255)
			isStuckSec++;
	} else {
		isStuckSec = 0;
	}
	lastIs = isv;
	if (abar && (ssts & 0xF) != 3) {
		if (phyDownSec < 255)
			phyDownSec++;
	} else {
		phyDownSec = 0;
	}
	uint8_t gs = curStage >= 5 ? gpuState() : 0;
	if (curStage >= 5)
		crumb(CrGpu, gs);
	if (stallSec == 10 || isStuckSec == 10 || phyDownSec == 10)
		sataLog("stall");
	{
		char live[160];
		snprintf(live, sizeof(live), "wake #%u +%us stage %u: SATA %02x, commands stuck %us, IS stuck %us, PHY down %us, "
				 "GPU %u", wakes, age, static_cast<unsigned>(curStage), static_cast<unsigned>(sataState()), stallSec,
				 isStuckSec, phyDownSec, static_cast<unsigned>(gs));
		setProperty("wake-monitor", live);
	}
	if (wdSec) {
		if (wdArmed && curStage < 5 && age >= wdSec)
			wakePanic("no kIOMessageSystemHasPoweredOn");
		if (stallSec >= 30)
			wakePanic("SATA port 0 has had the same commands outstanding for 30 s");
		if (isStuckSec >= 30)
			wakePanic("SATA port 0 interrupt status has not been cleared for 30 s (interrupt not delivered?)");
		if (phyDownSec >= 30)
			wakePanic("SATA port 0 PHY has been down for 30 s");
	}
	if (age < 300 && monRun && monTimer)
		monTimer->setTimeoutMS(1000);
	else
		monRun = false;
}

// 1.5.56: hibernation assist. Two power states; "on" needs the root domain's power, so SMC5920G drops to "off" as the
// system sleeps, after IOHibernateSystemSleep. Nothing here can keep the system awake.
static IOPMPowerState hibPowerStates[2] = {
	{kIOPMPowerStateVersion1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
	{kIOPMPowerStateVersion1, kIOPMPowerOn, kIOPMPowerOn, kIOPMPowerOn, 0, 0, 0, 0, 0, 0, 0, 0},
};

void SMC5920G::hibStart() {
	char f[8];
	hibOn = false; (void)f;                       // SMC8730G: no hibernation assist (8730G CMOS map unknown)
	IOPMrootDomain *rd = getPMRootDomain();
	if (rd) {
		OSData *st = OSDynamicCast(OSData, rd->getProperty("IOHibernateState"));
		if (st && st->getLength() == sizeof(uint32_t))
			hibStatePtr = static_cast<const volatile uint32_t *>(st->getBytesNoCopy());
	}
	if (hibOn && rd) {
		PMinit();
		rd->joinPMtree(this);
		hibPM = registerPowerDriver(this, hibPowerStates, 2) == kIOReturnSuccess;
		if (!hibPM)
			PMstop();
	}
	setProperty("hibernate-assist", !hibOn ? "off" : hibPM ? "ready, no sleep yet" : "NOT in the power tree");
	IOLog(LOGP "hibernation assist %s, IOHibernateState %s\n", !hibOn ? "off" : hibPM ? "ready" : "NOT in the power tree",
		  hibStatePtr ? "found" : "missing");
}

IOReturn SMC5920G::setPowerState(unsigned long state, IOService *dev) {
	if (hibPM && state == 0)
		hibAtSleep();
	return kIOPMAckImplied;
}

// PM thread, after IOHibernateSystemSleep: copy what the booter needs
void SMC5920G::hibAtSleep() {
	hibSleeps++;
	hibKeyLen = 0;
	IOPMrootDomain *rd = getPMRootDomain();
	OSData *key = rd ? OSDynamicCast(OSData, rd->getProperty("IOHibernateRTCVariables")) : nullptr;
	if (key && key->getLength() == sizeof(hibKey)) {
		memcpy(hibKey, key->getBytesNoCopy(), sizeof(hibKey));
		hibKeyLen = sizeof(hibKey);
	}
	IORegistryEntry *opt = IORegistryEntry::fromPath("/options", gIODTPlane);
	OSObject *o = opt ? opt->copyProperty("boot-image") : nullptr;
	OSData *img = OSDynamicCast(OSData, o);
	if (img && img->getLength() > 4 && img->getLength() < 1024) {
		if (OSData *c = OSData::withData(img)) {
			setProperty("hibernate-boot-image", c);
			c->release();
			hibImgAt = hibSleeps;
		}
	}
	OSSafeReleaseNULL(o);
	OSSafeReleaseNULL(opt);
}

// IOPlatformSleepAction (boot CPU, interrupts off): the key must be in CMOS 0x80 - 0xAB. No IOLog here.
// hibKeyRes: 0 no key this sleep, 1 already there (AppleRTC), 2 written here, 3 write failed, 4 not an 'AAPL' record
void SMC5920G::hibSleepAction() {
	hibKeyRes = 0;
	if (!hibOn || hibKeyLen != sizeof(hibKey))
		return;
	if (hibKey[0] != 'A' || hibKey[1] != 'A' || hibKey[2] != 'P' || hibKey[3] != 'L') {
		hibKeyRes = 4;
		return;
	}
	bool same = true;
	for (uint8_t i = 0; i < sizeof(hibKey); i++)
		if (cmosIn(1, static_cast<uint8_t>(0x80 + i)) != hibKey[i])
			same = false;
	if (same) {
		hibKeyRes = 1;
		return;
	}
	for (uint8_t i = 0; i < sizeof(hibKey); i++)
		cmosOut(1, static_cast<uint8_t>(0x80 + i), hibKey[i]);
	same = true;
	for (uint8_t i = 0; i < sizeof(hibKey); i++)
		if (cmosIn(1, static_cast<uint8_t>(0x80 + i)) != hibKey[i])
			same = false;
	hibKeyRes = same ? 2 : 3;
}

// IOPlatformWakeAction (boot CPU, interrupts off, before any driver wakes): what woke it. No IOLog here.
void SMC5920G::hibWakeAction() {
	// SMC8730G: PMBASE from the LPC bridge (D31:F0 + 0x40). One CPU, interrupts off here, so CF8 / CFC cannot be raced
	asm volatile("outl %0, %1" :: "a"(0x8000F840u), "Nd"(static_cast<uint16_t>(0xCF8)));
	uint16_t pm = static_cast<uint16_t>(inl32(0xCFC) & 0xFF80);
	if (pm) {
		wakePm1 = static_cast<uint32_t>(inb8(pm) | (inb8(static_cast<uint16_t>(pm + 1)) << 8));
		wakeGpe = inl32(static_cast<uint16_t>(pm + 0x20));
	}
	hibWokeS4 = hibStatePtr && *hibStatePtr == 2;  // kIOHibernateStateWakingFromHibernate
	hibKeyLeft = 0;
	if (hibOn && cmosIn(1, 0x80) == 'A' && cmosIn(1, 0x81) == 'A' && cmosIn(1, 0x82) == 'P' && cmosIn(1, 0x83) == 'L') {
		for (uint8_t i = 0; i < sizeof(hibKey); i++)
			cmosOut(1, static_cast<uint8_t>(0x80 + i), 0);
		hibKeyLeft = 1;
	}
}

void SMC5920G::hibAfterWake() {
	// char arrays, not pointer tables: mkkext / kxld take no SUBTRACTOR relocations (see bios1's biosWhy)
	static const char keyTxt[5][32] = {"none (not a hibernating sleep)", "in CMOS (AppleRTC)",
		"put into CMOS by SMC5920G", "CMOS write FAILED", "not an AAPL record"};
	static const char whyTxt[4][32] = {"timer", "power button", "lid, keyboard or another device", "unknown"};
	uint32_t w = 3;
	if (wakePm1 & 0x400)
		w = 0;
	else if (wakePm1 & 0x100)
		w = 1;
	else if (wakeGpe)
		w = 2;
	const char *why = whyTxt[w];
	char buf[240];
	snprintf(buf, sizeof(buf), "wake #%u from %s by %s (PM1_STS %04x, GPE0_STS %08x); image key %s; boot-image %s%s",
		wakes, hibWokeS4 ? "hibernation" : "sleep", why, wakePm1, wakeGpe, keyTxt[hibKeyRes < 5 ? hibKeyRes : 0],
		!hibPM ? "not watched" : hibImgAt && hibImgAt == hibSleeps ? "kept" : "none", hibKeyLeft ? "; leftover key cleared" : "");
	setProperty("wake-reason", why);
	setProperty("wake-from-hibernation", hibWokeS4);
	setProperty("wake-pm1", static_cast<unsigned long long>(wakePm1), 32);
	setProperty("wake-gpe0", static_cast<unsigned long long>(wakeGpe), 32);
	if (hibOn)
		setProperty("hibernate-assist", buf);
	IOLog(LOGP "%s\n", buf);
	if (hibWokeS4)
		ecSnapDue = true;                          // the EC was cold-started: full snapshot at the next 10 s tick
}

// IOPlatformSleepAction / IOPlatformWakeAction (IOCPUSleepKernel: boot CPU, just before / just after S3)
IOReturn SMC5920G::callPlatformFunction(const OSSymbol *functionName, bool waitForFunction,
										void *param1, void *param2, void *param3, void *param4) {
	if (functionName) {
		if (functionName->isEqualTo("IOPlatformSleepAction")) {
			setStage(2);
			hibSleepAction();                      // 1.5.56
			if (lidWake)
				lidWakeDrain();
			return kIOReturnSuccess;
		}
		if (functionName->isEqualTo("IOPlatformWakeAction")) {
			wakes++;
			pubValid = 0;                              // 1.5.39: publish every cached value again after a wake
			for (size_t i = 0; i < 4; i++)
				tickEcAt[i] = 0;
			if (lidWake) {                             // what woke us, before anything clears it
				lwGpeWake = inl32(0x1028);
				lwPm1Wake = inb8(0x1000) | (inb8(0x1001) << 8);
				lwEcWake = inb8(0x66);
				lwLog = true;
			}
			crumb(CrWakes, static_cast<uint8_t>(wakes));
			setStage(3);
			sataPcsWake();
			pataWakeAction();                      // 1.5.54
			hibWakeAction();                       // 1.5.56
			return kIOReturnSuccess;
		}
	}
	return IOService::callPlatformFunction(functionName, waitForFunction, param1, param2, param3, param4);
}

// 1.5.16: empty the EC's query queue (ACPI EC protocol on 0x62 / 0x66; interrupts are off, the ACPI EC driver is
// already powered down). Each wait is bounded (about 20 ms); at most 16 queries.
static bool ecPoll(uint8_t mask, uint8_t want) {
	for (uint32_t i = 0; i < 20000; i++)
		if ((inb8(0x66) & mask) == want)
			return true;
	return false;
}
void SMC5920G::lidWakeDrain() {
	lwN = 0;
	lwGpe0 = inl32(0x1028);
	lwEcSleep = inb8(0x66);
	for (int i = 0; i < 16; i++) {
		uint8_t st = inb8(0x66);
		if (st & 0x01) {                               // a byte nobody fetched
			(void)inb8(0x62);
			continue;
		}
		if (!(st & 0x20) || !ecPoll(0x02, 0))          // no SCI_EVT, or input buffer stuck
			break;
		outb8(0x66, 0x84);                             // QR_EC
		if (!ecPoll(0x01, 0x01))
			break;
		uint8_t q = inb8(0x62);
		if (lwN < sizeof(lwCodes))
			lwCodes[lwN] = q;
		lwN++;
		if (!q)
			break;
	}
	outb8(0x102B, 0x01);                               // GPE0_STS bit 24 (GPE 0x18), write 1 to clear
	lwGpe1 = inl32(0x1028);
}

// SSDT-RADIO v5 _Q90-_Q93 Notify (ACSM, 0x80): the EC switched a radio. Only a flag: this runs on AppleACPIPlatform's
// notification path, which must not wait for our work loop (a tick may be inside an EC read).
IOReturn SMC5920G::message(UInt32 type, IOService *provider, void *argument) {
	if (type == kIOACPIMessageDeviceNotification) {
		radioDirty = true;
		// 1.5.11: act on the WiFi / Bluetooth key now. Until 1.5.10 the state was re-read "on the next tick",
		// up to 1 s after the key. Not while asleep (the timer is stopped on purpose then).
		if (!asleep && timer) {
			timer->cancelTimeout();
			timer->setTimeoutMS(15);
		}
		return kIOReturnSuccess;
	}
	return IOService::message(type, provider, argument);
}

// 1.5.1: the start-time part of the 1.5.0 sleep/wake work, run once from the timer 20 s after start (1.5.0 did it in
// start(), while the 10.6 PS/2 controller and the rest of the boot drivers were still coming up).
void SMC5920G::lateInit() {
	logPower("at start");
	if (cfg("BcmTest", 0))
		bcmTest();
	lateDone = true;
	{                                              // 1.5.18: which critical temperature the EC / DSDT _CRT uses
		uint32_t e63 = 0;
		if (ecByte(0x63, e63)) {
			setProperty("ec-tj85", static_cast<unsigned long long>(e63 & 1), 32);
			IOLog(LOGP "EC 0x63 = 0x%02x: TJ85 %u -> firmware critical temperature %u C\n", e63, e63 & 1, (e63 & 1) ? 105 : 90);
			tj90 = !(e63 & 1);
			if (!(e63 & 1) && guardOn && !guardCool && guardC > 86) {
				guardC = 86;                       // EC cuts at 90 C on this board state: stay below it
				guardFanC = 76;
			}
		}
	}
	setupHpet();
	findSata();
	sataLog("boot");
	// SMC8730G: no SATA PCS wake restore (ICH8M D31:F2 0x92 rule, not mapped for ICH9M)
	if (sataCfg)
		IOLog(LOGP "SATA PCS %04x, MAP %04x at boot\n", pcsBoot, mapBoot);
	// SMC8730G: no PATA wake restore (ICH9M has no PATA function)
	if (traceOn) {
		readLastRecord();                          // the previous boot's record, before anything overwrites it
		loadPciNames();
		publishLastRecord();
	}
	{
		int64_t sk = measureTscSkew();
		setProperty("tsc-skew-boot", static_cast<unsigned long long>(sk), 64);
	}
	if (traceOn)
		traceArmed = true;
	if (traceOn) {
		crumb(CrMagic, CrumbMagic);
		setStage(0);
		crumb(CrTsc, 0);
		uint32_t back = 0;
		if (!pm2Dead) {
			if (!ecByte(CrMagic, back))
				verifyPending = true;              // EC not readable through ACPI yet: check on a later tick
			else if (back != CrumbMagic) {
				pm2Dead = true;                    // the write did not land where ACPI reads it: stop writing
				IOLog(LOGP "EC trace port check failed (0xF0 reads 0x%x), sleep trace off\n", back);
			}
		}
		uint32_t pci = 0, word = 0;
		if (lastValid) {
			pci = static_cast<uint32_t>(lastRec[CrPci0 - CrBase]) | (static_cast<uint32_t>(lastRec[CrPci1 - CrBase]) << 8) |
				(static_cast<uint32_t>(lastRec[CrPci2 - CrBase]) << 16) | (static_cast<uint32_t>(lastRec[CrPci3 - CrBase]) << 24);
			word = (static_cast<uint32_t>(lastRec[CrPhase - CrBase]) << 24) | (static_cast<uint32_t>(lastRec[CrLogin - CrBase]) << 16);
		}
		IOService *rd = getPMRootDomain();
		const OSSymbol *fn = OSSymbol::withCString("IOPMRegisterNVRAMTracePointHandler");
		if (rd && fn && !pm2Dead)
			traceReg = rd->callPlatformFunction(fn, false, reinterpret_cast<void *>(&traceHandler), this,
				reinterpret_cast<void *>(static_cast<uintptr_t>(pci)), reinterpret_cast<void *>(static_cast<uintptr_t>(word))) ==
				kIOReturnSuccess;
		OSSafeReleaseNULL(fn);
		setProperty("sleep-trace", pm2Dead ? "off: EC port 0x68/0x6C not usable" : verifyPending ?
			"on: EC RAM 0xF0-0xFE, check pending" :
			traceReg ? "on: EC RAM 0xF0-0xFE, PM trace handler registered" : "on: EC RAM 0xF0-0xFE (PM trace handler taken)");
	} else {
		setProperty("sleep-trace", "off");
	}
	if (traceOn && pm2Dead)
		traceArmed = false;
	IOLog(LOGP "sleep/wake trace %s, TSC vs HPET %s\n", !traceOn ? "off" : pm2Dead ? "off (EC port not usable)" :
		  traceReg ? "on" : "on (no PM trace handler)", hpet ? "on" : "off");
}

bool SMC5920G::start(IOService *provider) {
	if (!IOService::start(provider))
		return false;
	acpi = OSDynamicCast(IOACPIPlatformDevice, provider);
	absolutetime_to_nanoseconds(mach_absolute_time(), &ecStartNs);   // 1.5.42: "ec-ready" counts from here
	if (!acpi) {
		IOLog(LOGP "provider is not an ACPI device\n");
		return false;
	}

	UInt32 tj = 0;
	if (acpi->evaluateInteger("TJMX", &tj) == kIOReturnSuccess && tj >= 80 && tj <= 110)
		tjmax = static_cast<int32_t>(tj);
	setProperty("tjmax", static_cast<unsigned long long>(tjmax), 32);

	{
		uint32_t r[4];
		cpuid4(0, r);
		if (r[0] >= 6) {
			cpuid4(6, r);
			hasAperf = (r[2] & 1) != 0;            // APERF / MPERF present (Penryn: yes)
		}
		uint64_t hz = gPEClockFrequencyInfo.cpu_frequency_hz;   // = hw.cpufrequency, the TSC / MPERF rate
		if (hz >= 1000000000ULL && hz <= 5000000000ULL)
			nomKHz = hz / 1000ULL;
		setProperty("cpu-nominal-khz", static_cast<unsigned long long>(nomKHz), 32);
		setProperty("cpu-aperf-mperf", hasAperf);
	}
	dumpEvery = cfg("EcDumpSec", 0);
	if (dumpEvery && dumpEvery < 10) dumpEvery = 10;
	fanReg = cfg("FanReg", 0xFF);
	fanRegHi = cfg("FanRegHi", 0xFF);
	fanFormat = cfg("FanFormat", 0);
	fanScale = cfg("FanScale", 1);
	fanPoll = cfg("FanPollSec", 2);
	if (fanPoll < 1) fanPoll = 1;
	fanMinV = cfg("FanMin", 0);
	fanMaxV = cfg("FanMax", 0);
	if (fanReg > 0xFE) fanReg = 0xFF;
	if (fanRegHi > 0xFE) fanRegHi = 0xFF;
	if (fanReg != 0xFF && fanFormat == 3) {
		fanEc = true;
		if (fanScale < 100000 || fanScale > 10000000) fanScale = 983040;
		fanFloorMin = cfg("FanFloorMin", 1000);
		char flag[8];
		fanCtl = cfg("FanControl", 0) != 0 && !PE_parse_boot_argn("-smc5920g-nofanctl", flag, sizeof(flag));
		setProperty("fan-control", fanCtl);
		pm2FanOn = fanCtl && version_major >= 12 && cfg("FanPort2", 1) != 0 &&
			!PE_parse_boot_argn("-smc5920g-nopm2fan", flag, sizeof(flag));   // 1.5.51
#ifdef SMC5920G_DEBUG
		fanTraceOn = true;                         // 1.5.53
#else
		fanTraceOn = cfg("FanTrace", 0) != 0 || PE_parse_boot_argn("-smc5920g-fantrace", flag, sizeof(flag));
#endif
		setProperty("fan-trace", fanTraceOn);
		setProperty("fan-write-path", pm2FanOn ? "EC port 2 (ACPI FANW / FANL fallback)" : "ACPI FANW / FANL");
		if (fanMaxV < 4600)
			fanMaxV = 4600;                        // 1.5.44b: measured 4593 RPM (10.9.5, 84 - 89 C); raised further at run time
		setProperty("fan-max-rpm", static_cast<unsigned long long>(fanMaxV), 32);
		idleFanC = cfg("IdleFanC", 58);                // 1.5.35: 0 = no idle curve
		if (idleFanC && (idleFanC < 45 || idleFanC > 70)) idleFanC = 58;
		if (PE_parse_boot_argn("-smc5920g-noidlefan", flag, sizeof(flag)))
			idleFanC = 0;
		setProperty("fan-idle", idleFanC && fanCtl ? "waiting" : "off (IdleFanC = 0, -smc5920g-noidlefan or no fan control)");
	}
	{
		char flag[8];
		idaEngage = cfg("IdaEngage", 1) != 0 && !PE_parse_boot_argn("-smc5920g-noida", flag, sizeof(flag));
	}
	msrSnapshot();
	{
		char flag[8];
		traceOn = cfg("SleepTrace", 0) != 0 && !PE_parse_boot_argn("-smc5920g-notrace", flag, sizeof(flag));
		uint32_t wd = 0;
		if (PE_parse_boot_argn("smc5920g-wakewd", &wd, sizeof(wd)) && wd >= 10 && wd <= 600)
			wdSec = wd;
		lidOn = cfg("LidControl", 0) != 0 && !PE_parse_boot_argn("-smc5920g-nolid", flag, sizeof(flag));
		lidWake = false;                              // SMC8730G: the test writes the 5920G's GPE port
		if (lidWake) {
			setProperty("lid-wake-test", "armed: EC query queue is emptied before S3 (no sleep yet)");
			IOLog(LOGP "lid wake test on (-smc5920g-lidwake)\n");
		}
		if (lidOn && (!((inb8(0x1180) >> 6) & 1) || !((inb8(0x1184) >> 6) & 1))) {
			lidOn = false;                             // GPIO 6 is not a GPIO input here: not the 5920G's lid pin
			IOLog(LOGP "lid watcher off: GPIO 6 is not an input (USE_SEL %02x, IO_SEL %02x)\n", inb8(0x1180), inb8(0x1184));
		}
	}
	mchCalAdd = cfgSigned(getProperty("MchCalAdd"), 0);
	mchCalMul = cfgSigned(getProperty("MchCalMul"), 0);
	{
		char flag[8];
		btFix = cfg("BtWakeFix", 0) != 0 && !PE_parse_boot_argn("-smc5920g-nobtfix", flag, sizeof(flag));   // 1.5.7
		setProperty("bt-wake", btFix ? "watching (no wake yet)" : "off (BtWakeFix = 0 or -smc5920g-nobtfix)");
		// 1.5.34: 2 = power-cycle after every wake (the 1.5.8 default, dropped AirPods); 0 / 1 = only when the module
		// or its controller is still missing 8 s after the wake
		btAlways = cfg("BtWakeCycle", 0) >= 2 && !PE_parse_boot_argn("-smc5920g-nobtcycle", flag, sizeof(flag));
		setProperty("bt-wake-cycle", btAlways ? kOSBooleanTrue : kOSBooleanFalse);
		uint32_t lp = cfg("WlanLedPin", 0xFF);         // 1.5.6: 0x81 in the 5920G Info.plist (GPIO 1, active low: owner 22:53)
		if (lp == 0xFF || !(lp & ~0x83U))
			ledCfgPin = static_cast<uint8_t>(lp);
		wmiOn = cfg("WmiRadio", 0) != 0 && !PE_parse_boot_argn("-smc5920g-nowmi", flag, sizeof(flag));   // 1.5.58
		if (cfg("WlanLed", 0) == 0 || PE_parse_boot_argn("-smc5920g-noled", flag, sizeof(flag))) {
			ledOff = true;                             // 1.5.4: leave the WLAN LED GPIO alone
			setProperty("wlan-led", "off (WlanLed = 0 or -smc5920g-noled)");
		}
		plimitOn = cfg("PLimitSync", 1) != 0 && !PE_parse_boot_argn("-smc5920g-noplimit", flag, sizeof(flag));
		plimitHot = cfg("PLimitHot", 6);              // 1.5.23: the slowest P-state the controller goes to
		plimitHotC = cfg("PLimitHotC", 88);           // 1.5.33: 88 / 82 (were 92 / 86)
		plimitCoolC = cfg("PLimitCoolC", 82);
		if (plimitHot < 1 || plimitHot > 15) plimitHot = 6;
		if (plimitHotC < 60 || plimitHotC > 104) plimitHotC = 88;
		if (plimitCoolC >= plimitHotC) plimitCoolC = plimitHotC - 6;
		// 1.5.18 thermal guard
		guardOn = cfg("ThermalGuard", 1) != 0 && !PE_parse_boot_argn("-smc5920g-noguard", flag, sizeof(flag));
		guardC = cfg("GuardC", 95);                    // 1.5.33: 95 / 80 (1.5.30: 98 / 88)
		guardFanC = cfg("GuardFanC", 80);
		// 1.5.37: rise arming, release margin and samples; P-state limit release samples (see the header)
		guardRiseC = cfg("GuardRiseC", 88);
		guardRelC = cfg("GuardRelC", 6);               // 1.5.38: 6 / 3 (were 4 / 5)
		guardRelN = cfg("GuardRelN", 3);
		guardEcC = cfg("GuardEcC", 97);                // 1.5.38: EC backstop line and seconds between steps up
		guardStepS = cfg("GuardStepS", 5);
		if (guardEcC < 85 || guardEcC > 100) guardEcC = 97;   // review: at most 100 (5 C under the EC's 105 C cut)
		if (guardStepS < 5 || guardStepS > 60) guardStepS = 5;
		plimitRelN = cfg("PLimitRelN", 3);
		if (guardRiseC < 88 || guardRiseC > 100) guardRiseC = 88;   // 1.5.38: never below 88
		if (guardRelC < 3 || guardRelC > 15) guardRelC = 6;   // 1.5.44 (e): at least 3 C under the line
		if (guardRelN < 1 || guardRelN > 60) guardRelN = 3;
		if (plimitRelN < 1 || plimitRelN > 30) plimitRelN = 3;
		uint32_t cool = 0;
		if (guardC < 60 || guardC > 100) guardC = 95;  // 1.5.37: at most 100 (25 % from 102), under the 105 C cuts
		if (guardFanC < 50 || guardFanC > 110) guardFanC = 80;
		baseHotC = plimitHotC; baseCoolC = plimitCoolC; baseGuardC = guardC; baseGuardFanC = guardFanC;   // 1.5.19
		if (guardOn && PE_parse_boot_argn("smc5920g-cool", &cool, sizeof(cool)) && cool >= 70 && cool <= 100)
			applyCool(cool);
		setProperty("cool-mode", static_cast<unsigned long long>(guardCool), 32);
		{
			uint32_t r1[4];
			cpuid4(1, r1);
			hasOdcm = guardOn && (r1[3] & (1U << 22)) != 0;   // CPUID.1:EDX[22] ACPI: thermal monitor + clock modulation MSRs
		}
		setProperty("thermal-guard", guardOn ? (hasOdcm ? "watching" : "watching (fan only: no clock modulation MSR)") :
					"off (ThermalGuard = 0 or -smc5920g-noguard)");
		if (plimitOn)
			plimitSym = OSSymbol::withCString("SMC_PLimit_Notification");
		setProperty("plimit-sync", plimitOn);
#ifndef SMC5920G_LEO
		gpuGuardOn = cfg("GpuGuard", 0) != 0 && !PE_parse_boot_argn("-smc5920g-nogpuguard", flag, sizeof(flag));   // 1.5.36
		gpuGuardSay(gpuGuardOn ? "waiting" : "off (GpuGuard = 0 or -smc5920g-nogpuguard)");
#endif
		setProperty("smc5920g-version", SMC5920G_VERSION);                   // for the pref pane / menu bar app
		setProperty("wlan-led-mode", 0ULL, 32);
		setProperty("wlan-led-user", 0xFFULL, 32);
		setProperty("wlan-radio-cycles", 0ULL, 32);                 // 1.5.6: present from start
		setProperty("bt-radio-cycles", 0ULL, 32);
	}

	workloop = IOWorkLoop::workLoop();
	timer = IOTimerEventSource::timerEventSource(this, [](OSObject *owner, IOTimerEventSource *) {
		auto that = OSDynamicCast(SMC5920G, owner);
		if (that) that->timerFired();
	});
	if (!workloop || !timer || workloop->addEventSource(timer) != kIOReturnSuccess) {
		IOLog(LOGP "cannot create the timer\n");
		OSSafeReleaseNULL(timer);
		OSSafeReleaseNULL(workloop);
		return false;
	}
#ifndef SMC5920G_LEO
	gpuFbCall = thread_call_allocate([](thread_call_param_t p, thread_call_param_t) {   // 1.5.36 (see gpuFbAggr)
		auto t = static_cast<SMC5920G *>(p);
		if (t && !t->asleep)
			t->gpuFbAggr(t->gpuFbState, true);
	}, this);
#endif

	pollRadios();
	addTemp(K('T','C','0','C'), &coreTemp[0]);
	addTemp(K('T','C','1','C'), &coreTemp[1]);
	addTemp(K('T','C','0','D'), &cpuDie);
	addTemp(K('T','C','0','E'), &cpuDie);
	addTemp(K('T','C','0','F'), &cpuDie);
	addTemp(K('T','C','0','H'), &cpuDie);
	addTemp(K('T','C','0','P'), &cpuProx);
	addTemp(K('T','G','0','D'), &gpuTemp);
	addTemp(K('T','G','0','H'), &gpuTemp);
	addTemp(K('T','G','0','P'), &ecGpuTemp);
	if (fanReg != 0xFF) {
		if (fanEc)
			pollFanEc();
		else
			pollFan();
		addFanKeys();
	}
	{
		SMC_DATA z[2] {0, 0};
		VirtualSMCAPI::addKey(K('V','C','0','C'), vsmcPlugin.data,
			VirtualSMCAPI::valueWithData(z, sizeof(z), SmcKeyTypeFp2e, new VoltValue(&vcoreFp2e)));
	}
	pollMch();
	if (mchCalMul != 0) {
		addTemp(K('T','N','0','D'), &mchTemp);
		addTemp(K('T','N','0','P'), &mchTemp);
	}
	sortKeys();

	// 1.5.0 sleep / wake. 1.5.1: nothing of the trace / TSC / HPET work runs during boot; lateInit() does it 20 s after
	// start, from the timer, when every boot-time driver (PS/2 controller, EC, ACPI) is up.
	setProperty("sleep-trace", traceOn ? "starting (armed 20 s after the kext starts)" : "off");
	setProperty("IOPlatformSleepAction", static_cast<unsigned long long>(ActionPriority), 32);
	setProperty("IOPlatformWakeAction", static_cast<unsigned long long>(ActionPriority), 32);
	// 1.5.2: the wake monitor's work loop (always; the watchdog panic only with smc5920g-wakewd)
	wdLoop = IOWorkLoop::workLoop();
	monTimer = IOTimerEventSource::timerEventSource(this, [](OSObject *owner, IOTimerEventSource *) {
		auto that = OSDynamicCast(SMC5920G, owner);
		if (that) that->monFired();
	});
	if (!wdLoop || !monTimer || wdLoop->addEventSource(monTimer) != kIOReturnSuccess) {
		OSSafeReleaseNULL(monTimer);
		OSSafeReleaseNULL(wdLoop);
		wdSec = 0;
	}
	setProperty("wake-watchdog-sec", static_cast<unsigned long long>(wdSec), 32);
	pmNotifier = registerPrioritySleepWakeInterest(&pmHandler, this, nullptr);
	setProperty("sleep-wake-interest", pmNotifier != nullptr);
	hibStart();                                    // 1.5.56

	// 1.5.44: the EC gate is polled in the tick (AppleACPIEC attached to EC0 and idle, ECOK = 1; see the header)
	setProperty("ec-ready", "waiting for AppleACPIEC on EC0 (30 s after boot at the latest)");
	timer->setTimeoutMS(TimerMs);
	registerService();

	vsmcNotifier = VirtualSMCAPI::registerHandler(vsmcNotificationHandler, this);
	IOLog(LOGP "started " SMC5920G_VERSION ", Tj max %d, %u keys, fan %s (EC 0x%x/0x%x fmt %u), VirtualSMC notifier %s, sleep/wake %s, "
		  "trace %s, wake watchdog %u s\n", tjmax,
		  static_cast<unsigned>(vsmcPlugin.data.size()), fanReg != 0xFF ? "on" : "off", fanReg, fanRegHi, fanFormat,
		  vsmcNotifier ? "ok" : "FAILED", pmNotifier ? "ok" : "FAILED", !traceOn ? "off" : pm2Dead ? "port dead" :
		  traceReg ? "on" : "on (no PM handler)", wdSec);
	return true;                                   // 1.5.29: never false once the timer runs (see the header)
}

bool SMC5920G::vsmcNotificationHandler(void *sensors, void *refCon, IOService *vsmc, IONotifier *notifier) {
	if (!sensors || !vsmc)
		return false;
	auto &plugin = static_cast<SMC5920G *>(sensors)->vsmcPlugin;
	auto ret = vsmc->callPlatformFunction(VirtualSMCAPI::SubmitPlugin, true, sensors, &plugin, nullptr, nullptr);
	if (ret == kIOReturnSuccess) {
		IOLog(LOGP "submitted to VirtualSMC\n");
		return true;
	}
	if (ret != kIOReturnUnsupported)
		IOLog(LOGP "VirtualSMC rejected the plugin: 0x%x\n", ret);
	return false;
}

void SMC5920G::stop(IOService *provider) {
	IOLog(LOGP "stop is not supported\n");
}

SMC_RESULT FanKey::readAccess() {
	uint32_t r = 0;
	switch (kind) {
		case Actual: r = owner->fanRpm; break;
		case Min:    r = owner->fanReqMin ? owner->fanReqMin : owner->fanMinV; break;
		case Max:    r = owner->fanMaxV; break;
		case Target: r = (owner->fanForce & 1) ? owner->fanReqTgt : owner->fanTgtV; break;
		case Force: {
			uint32_t f = owner->fanForce;
			data[0] = static_cast<SMC_DATA>((f >> 8) & 0xFF);
			data[1] = static_cast<SMC_DATA>(f & 0xFF);
			return SmcSuccess;
		}
	}
	if (r > 16383) r = 16383;
	uint16_t v = static_cast<uint16_t>(r << 2);   // fpe2, big endian
	data[0] = static_cast<SMC_DATA>(v >> 8);
	data[1] = static_cast<SMC_DATA>(v & 0xFF);
	return SmcSuccess;
}

// Only the request is stored here; SMC5920G::fanControl applies it on the next fan poll.
SMC_RESULT FanKey::update(const SMC_DATA *src) {
	VirtualSMCValue::update(src);
	uint32_t raw = (static_cast<uint32_t>(src[0]) << 8) | src[1];
	switch (kind) {
		case Min:    owner->fanReqMin = raw >> 2; break;
		case Target: owner->fanReqTgt = raw >> 2; break;
		case Force:  owner->fanForce = raw; break;
		default: break;
	}
	return SmcSuccess;
}

// The 8730G's driver: SMC5920G with the hard switches above. A subclass, so every tool that looks for SMC5920G finds it.
class SMC8730G : public SMC5920G {
	OSDeclareDefaultStructors(SMC8730G)
};
OSDefineMetaClassAndStructors(SMC8730G, SMC5920G)

extern "C" kern_return_t SMC5920G_start(kmod_info_t *, void *) { return KERN_SUCCESS; }
extern "C" kern_return_t SMC5920G_stop(kmod_info_t *, void *) { return KERN_FAILURE; }

extern "C" {
__attribute__((visibility("default"))) kmod_info_t kmod_info = {
	nullptr, KMOD_INFO_VERSION, static_cast<uint32_t>(-1), "as.acer5920g.SMC8730G", SMC5920G_VERSION, -1, 0, 0, 0, 0,
	SMC5920G_start, SMC5920G_stop
};
}
