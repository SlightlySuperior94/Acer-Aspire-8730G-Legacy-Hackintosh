/*
 * BCM5722D
 * Copyright (C) 2010 Adlan Razalan <dev at adlan dot name dot my>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "Common.h"

#define super IOEthernetController

extern "C" boolean_t PE_parse_boot_argn(const char *arg_string, void *arg_ptr, int max_arg);

OSDefineMetaClassAndStructors(BCM5722D, IOEthernetController);

static const struct SupportedDevice
{
  UInt16 id;
  const char *model;
} devices[] = {
    { DEVICEID_BCM5722,  "BCM5722 NetXtreme Server Gigabit Ethernet" },
    { DEVICEID_BCM5754,  "BCM5754 NetXtreme Gigabit Ethernet" },
    { DEVICEID_BCM5754M, "BCM5754M NetXtreme Gigabit Ethernet" },
    { DEVICEID_BCM5755,  "BCM5755 NetXtreme Gigabit Ethernet" },
    { DEVICEID_BCM5755M, "BCM5755M NetXtreme Gigabit Ethernet" },
    { DEVICEID_BCM5787,  "BCM5787 NetLink (TM) Gigabit Ethernet" },
    { DEVICEID_BCM5787M, "BCM5787M NetLink (TM) Gigabit Ethernet" },
    { DEVICEID_BCM5906,  "BCM5906 NetLink (TM) Fast Ethernet" },
    { DEVICEID_BCM5906M, "BCM5906M NetLink (TM) Fast Ethernet" },
    { DEVICEID_BCM57788, "BCM57788 NetLink (TM) Gigabit Ethernet" },
    { 0x1684, "BCM5764M NetXtreme Gigabit Ethernet" },
    { DEVICEID_BCM5784,  "BCM5784 NetLink Gigabit Ethernet" },
    { DEVICEID_BCM57785, "BCM57785 NetLink (TM) Gigabit Ethernet" },
    { DEVICEID_BCM57781, "BCM57781 NetLink (TM) Gigabit Ethernet" },
    { DEVICEID_BCM57780, "BCM57780 NetLink (TM) Gigabit Ethernet" },
    { DEVICEID_BCM5752,  "BCM5752 NetLink (TM) Gigabit Ethernet" },
    { DEVICEID_BCM5761,  "BCM5761 NetLink (TM) Gigabit Ethernet" },
    { DEVICEID_BCM5761E, "BCM5761E NetLink (TM) Gigabit Ethernet" },  { 0, NULL }
};


#pragma mark -
#pragma mark - IOService methods


bool BCM5722D::start(IOService *provider)
{
    IOLog("BCM5722D (Build date/time: %s %s)\n", __DATE__, __TIME__);

    bool success = false;
    bool started = false;

    do {

        if (!super::start(provider)) {
            break;
        }

        started = true;

        // 8730G 1.0.1: hardware TSO only with the boot-arg -bcm5764m-tso (never run on this chip)
        {
            UInt32 tso = 0;
            #ifdef LEO105
            (void)tso; tsoEnabled = false;      // 10.5 has no TCP segmentation offload
#else
            tsoEnabled = PE_parse_boot_argn("-bcm5764m-tso", &tso, sizeof(tso));
#endif
            txCopiedPackets = 0;
            linkPollFixes = linkPollMiss = 0;
            rxChecksumBad = txQueueKicks = txStuckTicks = txStuckEvents = 0;
            txLastConsumer = 0;
            IOLog("BCM5764M 1.0.2 (8730G, from BCM5722D 2.5.5): TSO %s (boot-arg -bcm5764m-tso), receive checksums checked\n", tsoEnabled ? "on" : "off");
        }

        pciNub = OSDynamicCast(IOPCIDevice, provider);

        if (!pciNub) {
            break;
        }

        pciNub->retain();

        if (!pciNub->open(this)) {
            break;
        }

        csrMap = pciNub->mapDeviceMemoryWithRegister(kIOPCIConfigBaseAddress0);

        if (!csrMap) {
            break;
        }

        csrBase = (volatile void *)csrMap->getVirtualAddress();

        if (!setupDriver(provider)) {
            break;
        }

        if (!allocateDriverMemory()) {
            break;
        }

        if (!initializePCIConfig() || !prepareDriver()) {
            break;
        }

        if (!probePHY()) {
            break;
        }

        probeMediaCapability();

        if(!publishMediumDictionary(mediumDict)) {

            Log("Failed to publish medium dictionary");
            break;

        }

        interruptSource->enable();

        success = true;

    } while (false);

    if (pciNub) {
        pciNub->close(this);
    }

    do {

        if (!success) {
            break;
        }

        success = false;

        if (!attachInterface((IONetworkInterface **)&netIface, false)) {
            break;
        }

        netIface->registerService();

        success = true;

    } while (false);

    if (started && !success) {
        BCM5722D::stop(provider);     // 1.0.1: also takes the event sources off the work loop
    } else {
        Log("Loaded successfully");
    }

    return success;
} // start()


void BCM5722D::stop(IOService *provider)
{
    if (interruptSource) {

        interruptSource->disable();
        workLoop->removeEventSource(interruptSource);

    }

    if (timerSource) {

        timerSource->cancelTimeout();
        workLoop->removeEventSource(timerSource);

    }

    super::stop(provider);
} // stop()


void BCM5722D::free(void)
{
#define RELEASE(x) do { if (x) { (x)->release(); (x) = 0; } } while(0)

    freeDescriptorMemory(&txMD);
    freeDescriptorMemory(&rxMD);
    freeDescriptorMemory(&rxReturnMD);
    freeDescriptorMemory(&statusBlockMD);   // 5920G 2.5.3: was never given back

    RELEASE(txCursor);
    RELEASE(rxCursor);
    RELEASE(mediumDict);
    RELEASE(interruptSource);
    RELEASE(timerSource);
    RELEASE(workLoop);
    RELEASE(netIface);
    RELEASE(csrMap);
    RELEASE(pciNub);

    super::free();
} // free()


#pragma mark -
#pragma mark IOEthernetController methods


IOReturn BCM5722D::getHardwareAddress(IOEthernetAddress *address)
{
    memcpy(address, &ethAddress, kIOEthernetAddressSize);

    return kIOReturnSuccess;
} // getHardwareAddress()


IOReturn BCM5722D::setHardwareAddress(const IOEthernetAddress *address)
{
    memcpy(&ethAddress, address, kIOEthernetAddressSize);

    configureMACAddress();

    return kIOReturnSuccess;
} // setHardwareAddress()


IOReturn BCM5722D::setMulticastMode(bool active)
{
    return kIOReturnSuccess;
} // setMulticastMode()


IOReturn BCM5722D::setMulticastList(IOEthernetAddress *addrs, UInt32 count)
{
    UInt32 hashReg[4] = {0};
    UInt32 regIndex;
    UInt32 bitPosition;
    UInt32 crc;
    int i;

    if (count) {

        for (i = 0; i < count; i++) {

            crc = computeEthernetCRC((const UInt8 *)(addrs + i), 6);
            bitPosition = ~crc & 0x7F;
            regIndex = (bitPosition & 0x60) >> 5;
            bitPosition &= 0x1F;
            hashReg[regIndex] |= (1 << bitPosition);

        }

        writeCSR(EMAC_HASH_0, hashReg[0]);
        writeCSR(EMAC_HASH_1, hashReg[1]);
        writeCSR(EMAC_HASH_2, hashReg[2]);
        writeCSR(EMAC_HASH_3, hashReg[3]);

    }

    return kIOReturnSuccess;
} // setMulticastList()


IOReturn BCM5722D::setPromiscuousMode(bool active)
{
    if (active) {
        rxMode |= EMAC_RXMODE_PROMISCMODE;
    } else {
        rxMode &= ~EMAC_RXMODE_PROMISCMODE;
    }

    promiscuousModeEnabled = active;

    writeCSR(EMAC_RXMODE, rxMode);

    return kIOReturnSuccess;
} // setPromiscuousMode()


#pragma mark -
#pragma mark - IONetworkController methods


IOReturn BCM5722D::enable(IONetworkInterface *iface)
{
    bool success = false;

    do {

        if (adapterEnabled) {
            break;
        }

        if (!pciNub->open(this)) {
            break;
        }

        // 1.0.2: a sleep can clear the word-swap bit, and stopAdapter() already uses the registers
        pciNub->extendedConfigWrite32(BPCI_MISCHOSTCTL, pciMiscHostControl);

        stopAdapter();

        resetPHY();

        resetAdapter();

        initializeAdapter();

        configureMACAddress();

        if (!initRxRing()) {
            break;
        }

        if (!initTxRing()) {
            break;
        }

        clearStatistics();

        setBit(PCIE_TRANSCTL, PCIE_TRANSCTL_1SHOTMSI);

        enableInterrupts(true);

        timerSource->setTimeoutMS(kWatchDogTimeout);

        selectMedium(getSelectedMedium());

        // 5920G 2.4.0: PHY setup + real link state (z3DD3r "Fix the sleep/wake issue"); a bare
        // setLinkStatus(Valid) left the link down after wake until the cable was pulled.
        serviceLinkInterrupt();

        // 5920G 2.5.0: cap TSO bursts (10.6 TCP allows a 65535-byte IP datagram, 14 more
        // with the Ethernet header) so a frame handed to the chip never passes 64 KB.
#ifndef LEO105
        if (tsoEnabled && iface && iface->getIfnet()) {
            ifnet_set_tso_mtu(iface->getIfnet(), AF_INET, 65535 - ETHER_HDR_LEN - 4);
        }
#endif
        transmitQueue->setCapacity(txQueueLength);
        transmitQueue->start();

        queueStalled = false;
        adapterEnabled = true;
        success = true;

    } while (false);

    return (success ? kIOReturnSuccess : kIOReturnIOError);
} // enable()


IOReturn BCM5722D::disable(IONetworkInterface *iface)
{
    bool success = false;

    do {

        if (!adapterEnabled) {
            break;
        }

        transmitQueue->stop();
        transmitQueue->setCapacity(0);
        transmitQueue->flush();
        queueStalled = false;

        timerSource->cancelTimeout();

        enableInterrupts(false);

        setLinkStatus(kIONetworkLinkValid, 0);

        stopAdapter();

        resetAdapter();

        applyClkReq(true);            // 1.0.1: as it was found, for sleep and the next system

        // 5920G 2.5.4 (28 Nov: 10.6.8's 2.3.6 driver read 00:00:00:00:00:00 after a warm restart out of 2.5.3): leave
        // the card's own address in its address registers, where the next system's driver reads it
        if (ethAddress.bytes[0] | ethAddress.bytes[1] | ethAddress.bytes[2] | ethAddress.bytes[3] |
            ethAddress.bytes[4] | ethAddress.bytes[5])
            configureMACAddress();

        freeRxRing();

        freeTxRing();

        pciNub->close(this);

        adapterEnabled = false;
        success = true;

    } while (false);

    return (success ? kIOReturnSuccess : kIOReturnIOError);
} // disable()


void BCM5722D::systemWillShutdown(IOOptionBits specifier)
{
    DebugLog("systemWillShutdown() ===>\n");

    if ((kIOMessageSystemWillPowerOff | kIOMessageSystemWillRestart) & specifier)
        disable(netIface);

    DebugLog("systemWillShutdown() <===\n");

    /* Must call super shutdown or system will stall. */
    super::systemWillShutdown(specifier);
}


bool BCM5722D::createWorkLoop()
{
    workLoop = IOWorkLoop::workLoop();

    return (workLoop != 0);
} // createWorkLoop()


IOWorkLoop* BCM5722D::getWorkLoop() const
{
    return workLoop;
} // getWorkLoop()


IOOutputQueue* BCM5722D::createOutputQueue()
{
    return IOBasicOutputQueue::withTarget(this, txQueueLength);
} // createOutputQueue()


IOReturn BCM5722D::getChecksumSupport(UInt32 *checksumMask,
                                      UInt32 checksumFamily,
                                      bool isOutput)
{
    *checksumMask = 0;

    if (checksumFamily == kChecksumFamilyTCPIP) {

        *checksumMask = (kChecksumIP | kChecksumTCP | kChecksumUDP);

        return kIOReturnSuccess;

    }

    return kIOReturnUnsupported;
} // getChecksumSupport()


bool BCM5722D::configureInterface(IONetworkInterface *iface)
{
    IONetworkData *data;

    if (!super::configureInterface(iface)) {
        return false;
    }

    data = iface->getNetworkData(kIONetworkStatsKey);

    if (!data || !(networkStats = (IONetworkStats *)data->getBuffer())) {
        return false;
    }

    data = iface->getNetworkData(kIOEthernetStatsKey);

    if (!data || !(ethernetStats = (IOEthernetStats *)data->getBuffer())) {
        return false;
    }

    return true;
} // configureInterface()


IOReturn BCM5722D::getMaxPacketSize(UInt32 *maxSize) const
{
    *maxSize = kIOEthernetMaxPacketSize + 4;

    return kIOReturnSuccess;
} // getMaxPacketSize()


#pragma mark -
#pragma mark Identity


const OSString* BCM5722D::newModelString() const
{
    for (int i = 0; devices[i].id; i++) {
        if (devices[i].id == deviceID) {
			Log("Model: %s", devices[i].model);
            return OSString::withCString(devices[i].model);
        }
    }

    return OSString::withCString("Unknown Model");
} // newModelString()


const OSString* BCM5722D::newRevisionString() const
{
    char revision[3] = { 0 };

    snprintf(revision, sizeof(revision), "%X", GET_REVID(asicRevision));

    return OSString::withCString(revision);
} // newRevisionString()


const OSString* BCM5722D::newVendorString() const
{
    return OSString::withCString("Broadcom");
}


#pragma mark -
#pragma mark Medium


IOReturn BCM5722D::selectMedium(const IONetworkMedium *medium)
{
    bool success = false;

    if (OSDynamicCast(IONetworkMedium, medium) == 0) {
        medium = IONetworkMedium::getMediumWithType(mediumDict,
                                                    kIOMediumEthernetAuto);
    }

    if (setMedium(medium) == kIOReturnSuccess) {

        setSelectedMedium(medium);
        success = true;

    }

    return (success ? kIOReturnSuccess : kIOReturnIOError);
} // selectMedium()


#pragma mark -
#pragma mark Work


// ---- 5920G 2.5.0 TX helpers (recipes from the Linux tg3 driver, 5787 = 5755_PLUS) ----


// tg3 SHORT_DMA_BUG (5755_PLUS): a DMA segment of 8 bytes or less can hang the send
// engine. tg3_4g_overflow_test: a segment that ends within 8 bytes of a 4 GB line.
static bool txSegmentsHitHardwareBug(const IOPhysicalSegment *seg, UInt32 count)
{
    for (UInt32 i = 0; i < count; i++) {
        UInt32 base = (UInt32)((UInt64)seg[i].location & 0xFFFFFFFFULL);
        UInt32 len  = (UInt32)seg[i].length;

        if (len <= 8) {
            return true;
        }
        if ((UInt32)(base + len + 8) < base) {
            return true;
        }
    }
    return false;
}

// Copy a packet into fresh clusters; no piece is left at 16 bytes or less.
// (tg3 does the same with skb_copy in tigon3_dma_hwbug_workaround.)
static mbuf_t txCopyPacket(mbuf_t m)
{
    size_t total = mbuf_pkthdr_len(m);
    mbuf_t n = 0;

    if (total == 0) {
        return 0;
    }

    if (total <= 2048) {           // one 2 KB cluster (MCLBYTES): never crosses a page
        if (mbuf_getpacket(MBUF_DONTWAIT, &n) != 0 || n == 0) {
            return 0;
        }
        if (mbuf_copydata(m, 0, total, mbuf_data(n)) != 0) {
            mbuf_freem(n);
            return 0;
        }
        mbuf_setlen(n, total);
        mbuf_pkthdr_setlen(n, total);
        return n;
    }

    if (mbuf_allocpacket(MBUF_DONTWAIT, total, NULL, &n) != 0 || n == 0) {
        return 0;
    }

    size_t off = 0;
    mbuf_t c = n, last = 0;

    while (c != 0 && off < total) {
        size_t room = mbuf_len(c) + mbuf_trailingspace(c);
        size_t left = total - off;
        size_t take = (left < room) ? left : room;

        if (take < left && (left - take) <= 16 && take > 64) {
            take -= 32;     // keep the last piece clear of the short-DMA bug
        }
        if (take == 0 || mbuf_copydata(m, off, take, mbuf_data(c)) != 0) {
            mbuf_freem(n);
            return 0;
        }
        mbuf_setlen(c, take);
        off += take;
        last = c;
        c = mbuf_next(c);
    }

    if (off != total || last == 0) {
        mbuf_freem(n);
        return 0;
    }
    if (c != 0) {                  // spare chunks: cut them off
        mbuf_setnext(last, 0);
        mbuf_freem(c);
    }
    mbuf_pkthdr_setlen(n, total);
    return n;
}

static bool txPull(mbuf_t *mp, size_t need)
{
    if (mbuf_len(*mp) >= need) {
        return true;
    }
    if (mbuf_pkthdr_len(*mp) < need) {
        return false;
    }
    return (mbuf_pullup(mp, need) == 0 && *mp != 0);   // on failure pullup frees the chain
}

// IPv4 TSO, the tg3 HW_TSO_2 recipe: IP checksum 0, IP total length = MSS + headers,
// TCP checksum 0 (the chip fills in both per segment), header length in bits 15:9 of the
// MSS field, CPU pre/post DMA flags on every BD. Returns false for anything it cannot
// segment safely; *mp is 0 if the chain was freed.
static bool txPrepareTSO4(mbuf_t *mp, UInt32 mss, UInt16 *mssField)
{
    if (mss == 0 || mss > 0x7FF || mbuf_pkthdr_len(*mp) > 65535) {
        return false;
    }
    if (!txPull(mp, ETHER_HDR_LEN + 20)) {
        return false;
    }

    UInt8 *p = (UInt8 *)mbuf_data(*mp);
    size_t l2 = ETHER_HDR_LEN;
    UInt16 etype = (UInt16)((p[12] << 8) | p[13]);

    if (etype == 0x8100) {         // inline VLAN header
        l2 += 4;
        if (!txPull(mp, l2 + 20)) {
            return false;
        }
        p = (UInt8 *)mbuf_data(*mp);
        etype = (UInt16)((p[16] << 8) | p[17]);
    }
    if (etype != 0x0800) {
        return false;
    }

    UInt8 *ip = p + l2;
    size_t ipLen = (size_t)(ip[0] & 0x0F) * 4;

    if ((ip[0] >> 4) != 4 || ipLen < 20 || ip[9] != 6 /* TCP */) {
        return false;
    }
    if (!txPull(mp, l2 + ipLen + 20)) {
        return false;
    }

    p = (UInt8 *)mbuf_data(*mp);
    ip = p + l2;
    size_t tcpLen = (size_t)(ip[ipLen + 12] >> 4) * 4;
    size_t hdrLen = ipLen + tcpLen;

    if (tcpLen < 20 || hdrLen > 124) {
        return false;
    }
    if (!txPull(mp, l2 + hdrLen)) {
        return false;
    }

    p = (UInt8 *)mbuf_data(*mp);
    ip = p + l2;
    UInt8 *th = ip + ipLen;
    UInt32 ipTotal = mss + (UInt32)hdrLen;

    ip[2] = (UInt8)(ipTotal >> 8);
    ip[3] = (UInt8)(ipTotal & 0xFF);
    ip[10] = 0;
    ip[11] = 0;
    th[16] = 0;
    th[17] = 0;

    *mssField = (UInt16)(mss | (hdrLen << 9));
    return true;
}


#ifndef LEO105
UInt32 BCM5722D::getFeatures() const
{
    UInt32 features = super::getFeatures();

    if (tsoEnabled) {
        features |= kIONetworkFeatureTSOIPv4;
    }
    return features;
} // getFeatures()
#endif


UInt32 BCM5722D::outputPacket(mbuf_t m, void *param)
{
    IOPhysicalSegment   segments[kTxMaxSegmentCount];
    UInt32              segmentCount;
    UInt16              bdFlags = 0;
    UInt16              bdVlanTag = 0;
    UInt16              bdMss = 0;
    bool                replaced = false;   // the queue's mbuf pointer is no longer ours to hand back

    if (txFreeSlot == 0) {
        // 5920G 2.5.1: flag first, then look again. serviceTxInterrupt frees slots and then reads the
        // flag; with the flag set before this second look, one side always sees the other, so the
        // queue cannot stall with nobody left to restart it (2.5.0 lost that race under load).
        queueStalled = true;
        __sync_synchronize();
        if (txFreeSlot == 0) {
            DebugLog("Output queue stalled");
            return kIOReturnOutputStall;
        }
        queueStalled = false;
    }

#ifndef LEO105
    mbuf_tso_request_flags_t tsoRequest = 0;
    u_int32_t tsoMss = 0;

    if (mbuf_get_tso_requested(m, &tsoRequest, &tsoMss) == 0 && (tsoRequest & MBUF_TSO_IPV4)) {
        mbuf_t original = m;

        if (!tsoEnabled || !txPrepareTSO4(&m, tsoMss, &bdMss)) {
            if (m) {
                freePacket(m);
            }
            BUMP_NETSTAT(outputErrors);
            return kIOReturnOutputDropped;
        }
        replaced = (m != original);
        bdFlags = TXBDFLAG_CPU_PRE_DMA | TXBDFLAG_CPU_POST_DMA;
    } else
#endif
    {
        UInt32 bdChecksumFlags = 0;

        getChecksumDemand(m, kChecksumFamilyTCPIP, &bdChecksumFlags);

        if (bdChecksumFlags & kChecksumIP) {
            bdFlags |= TXBDFLAG_IP_CHECKSUM;
        }

        if (bdChecksumFlags & (kChecksumTCP | kChecksumUDP)) {
            bdFlags |= TXBDFLAG_TCP_UDP_CHECKSUM;
        }
    }

    UInt32 vlanTag = 0;

    if (getVlanTagDemand(m, &vlanTag)) {
        bdFlags |= TXBDFLAG_VLAN_TAG;
        bdVlanTag = (UInt16)vlanTag;
    }

    segmentCount = txCursor->getPhysicalSegmentsWithCoalesce(m, segments, kTxMaxSegmentCount);

    if (segmentCount == 0) {
        freePacket(m);
        BUMP_NETSTAT(outputErrors);

        return kIOReturnOutputDropped;
    }

    if (segmentCount > (UInt32)txFreeSlot) {
        if (replaced) {
            freePacket(m);
            BUMP_NETSTAT(outputErrors);
            return kIOReturnOutputDropped;
        }
        DebugLog("%u -> %u segments, %u free, consumer index: %u", (unsigned int)mbuf_pkthdr_len(m), (unsigned int)segmentCount, txFreeSlot, txLocalConsumerIdx);
        queueStalled = true;                      // 5920G 2.5.1: same flag-then-recheck as above
        __sync_synchronize();
        if (segmentCount > (UInt32)txFreeSlot) {
            return kIOReturnOutputStall;
        }
        queueStalled = false;
    }

    if (txSegmentsHitHardwareBug(segments, segmentCount)) {
        mbuf_t copy = txCopyPacket(m);

        freePacket(m);
        m = copy;

        if (m) {
            segmentCount = txCursor->getPhysicalSegmentsWithCoalesce(m, segments, kTxMaxSegmentCount);
        }
        if (m == 0 || segmentCount == 0 || segmentCount > (UInt32)txFreeSlot ||
            txSegmentsHitHardwareBug(segments, segmentCount)) {
            if (m) {
                freePacket(m);
            }
            BUMP_NETSTAT(outputErrors);
            return kIOReturnOutputDropped;
        }
        txCopiedPackets++;
    }

    int producer = txProducerIdx;
    int lastSegment = producer;

    for (UInt32 i = 0; i < segmentCount; i++) {
        txBD[producer].addressHigh = HOSTADDRESS_HI(segments[i].location);
        txBD[producer].addressLow = HOSTADDRESS_LO(segments[i].location);
        txBD[producer].length = segments[i].length;
        txBD[producer].flags = bdFlags;
        txBD[producer].vlanTag = bdVlanTag;
        txBD[producer].mss = bdMss;   // 0, or MSS | header length << 9 for TSO

        lastSegment = producer;
        INCREMENT(producer, kTxBDCount);
    }

    txBD[lastSegment].flags |= TXBDFLAG_PACKET_END;
    txPacketArray[txProducerIdx] = m;

    writeMailbox(HPMBX_TXPIDX_LO, producer);

    OSAddAtomic16(-(SInt16)segmentCount, &txFreeSlot);
    txProducerIdx = producer;
    BUMP_NETSTAT(outputPackets);

    return kIOReturnOutputSuccess;
} // outputPacket()
