/* LucyRTL8125Ethernet.cpp -- RTL8125 driver class implementation.
*
* Copyright (c) 2020 Laura Müller <laura-mueller@uni-duesseldorf.de>
* All rights reserved.
*
* This program is free software; you can redistribute it and/or modify it
* under the terms of the GNU General Public License as published by the Free
* Software Foundation; either version 2 of the License, or (at your option)
* any later version.
*
* This program is distributed in the hope that it will be useful, but WITHOUT
* ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
* FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
* more details.
*
* Driver for Realtek RTL8125 PCIe 2.5GB ethernet controllers.
*
* This driver is based on Realtek's r8125 Linux driver (9.003.04).
*/

#include "LucyRTL8125Ethernet.hpp"

#pragma mark --- function prototypes ---

static inline void prepareTSO4(mbuf_t m, UInt32 *tcpOffset, UInt32 *mss);
static inline void prepareTSO6(mbuf_t m, UInt32 *tcpOffset, UInt32 *mss);

static inline u32 ether_crc(int length, unsigned char *data);


#pragma mark --- static data ---

//static const char *speed10GName = "10 Gigabit";
static const char *speed5GName = "5 Gigabit";
static const char *speed25GName = "2.5 Gigabit";
static const char *speed1GName = "1 Gigabit";
static const char *speed100MName = "100 Megabit";
static const char *speed10MName = "10 Megabit";
static const char *duplexFullName = "full-duplex";
static const char *duplexHalfName = "half-duplex";
static const char *offFlowName = "no flow-control";
static const char *onFlowName = "flow-control";

#define _R(NAME,SNAME,MAC,RCR,MASK,JumFrameSz) \
    { .name = NAME, .speed_name = SNAME, .mcfg = MAC, .RCR_Cfg = RCR, .RxConfigMask = MASK, .jumbo_frame_sz = JumFrameSz }

const struct RtlChipInfo rtlChipInfo[NUM_CHIPS] {
    _R("RTL8125A",
    "2.5",
    CFG_METHOD_2,
    Rx_Fetch_Number_8 | EnableInnerVlan | EnableOuterVlan | (RX_DMA_BURST_256 << RxCfgDMAShift),
    0xff7e5880,
    Jumbo_Frame_9k),

    _R("RTL8125A",
    "2.5",
    CFG_METHOD_3,
    Rx_Fetch_Number_8 | EnableInnerVlan | EnableOuterVlan | (RX_DMA_BURST_256 << RxCfgDMAShift),
    0xff7e5880,
    Jumbo_Frame_9k),

    _R("RTL8125B",
    "2.5",
    CFG_METHOD_4,
    Rx_Fetch_Number_8 | RxCfg_pause_slot_en | EnableInnerVlan | EnableOuterVlan | (RX_DMA_BURST_256 << RxCfgDMAShift),
    0xff7e5880,
    Jumbo_Frame_9k),

    _R("RTL8125B",
    "2.5",
    CFG_METHOD_5,
    Rx_Fetch_Number_8 | RxCfg_pause_slot_en | EnableInnerVlan | EnableOuterVlan | (RX_DMA_BURST_256 << RxCfgDMAShift),
    0xff7e5880,
    Jumbo_Frame_9k),

    _R("RTL8168KB",
    "2.5",
    CFG_METHOD_6,
    Rx_Fetch_Number_8 | EnableInnerVlan | EnableOuterVlan | (RX_DMA_BURST_256 << RxCfgDMAShift),
    0xff7e5880,
    Jumbo_Frame_9k),

    _R("RTL8168KB",
    "2.5",
    CFG_METHOD_7,
    Rx_Fetch_Number_8 | RxCfg_pause_slot_en | EnableInnerVlan | EnableOuterVlan | (RX_DMA_BURST_256 << RxCfgDMAShift),
    0xff7e5880,
    Jumbo_Frame_9k),

    _R("RTL8125BP",
    "2.5",
    CFG_METHOD_8,
    Rx_Fetch_Number_8 | Rx_Close_Multiple | RxCfg_pause_slot_en | EnableInnerVlan | EnableOuterVlan | (RX_DMA_BURST_256 << RxCfgDMAShift),
    0xff7e5880,
    Jumbo_Frame_9k),

    _R("RTL8125BP",
    "2.5",
    CFG_METHOD_9,
    Rx_Fetch_Number_8 | Rx_Close_Multiple | RxCfg_pause_slot_en | EnableInnerVlan | EnableOuterVlan | (RX_DMA_BURST_256 << RxCfgDMAShift),
    0xff7e5880,
    Jumbo_Frame_9k),

    _R("RTL8125D",
    "2.5",
    CFG_METHOD_10,
    Rx_Fetch_Number_8 | Rx_Close_Multiple | RxCfg_pause_slot_en | EnableInnerVlan | EnableOuterVlan | (RX_DMA_BURST_256 << RxCfgDMAShift),
    0xff7e5880,
    Jumbo_Frame_9k),

    _R("RTL8125D",
    "2.5",
    CFG_METHOD_11,
    Rx_Fetch_Number_8 | Rx_Close_Multiple | RxCfg_pause_slot_en | EnableInnerVlan | EnableOuterVlan | (RX_DMA_BURST_256 << RxCfgDMAShift),
    0xff7e5880,
    Jumbo_Frame_9k),

    _R("RTL8125CP",
    "2.5",
    CFG_METHOD_12,
    Rx_Fetch_Number_8 | Rx_Close_Multiple | RxCfg_pause_slot_en | EnableInnerVlan | EnableOuterVlan | (RX_DMA_BURST_256 << RxCfgDMAShift),
    0xff7e5880,
    Jumbo_Frame_9k),

    _R("RTL8168KD",
    "2.5",
    CFG_METHOD_13,
    Rx_Fetch_Number_8 | Rx_Close_Multiple | RxCfg_pause_slot_en | EnableInnerVlan | EnableOuterVlan | (RX_DMA_BURST_256 << RxCfgDMAShift),
    0xff7e5880,
    Jumbo_Frame_9k),
    
    _R("RTL8126A",
    "5",
    CFG_METHOD_31,
    Rx_Fetch_Number_8 | RxCfg_pause_slot_en | EnableInnerVlan | EnableOuterVlan | (RX_DMA_BURST_512 << RxCfgDMAShift),
    0xff7e5880,
    Jumbo_Frame_9k),

    _R("RTL8126A",
    "5",
    CFG_METHOD_32,
    Rx_Fetch_Number_8 | Rx_Close_Multiple | RxCfg_pause_slot_en | EnableInnerVlan | EnableOuterVlan | (RX_DMA_BURST_512 << RxCfgDMAShift),
    0xff7e5880,
    Jumbo_Frame_9k),

    _R("RTL8126A",
    "5",
    CFG_METHOD_33,
    Rx_Fetch_Number_8 | Rx_Close_Multiple | RxCfg_pause_slot_en | EnableInnerVlan | EnableOuterVlan | (RX_DMA_BURST_512 << RxCfgDMAShift),
    0xff7e5880,
    Jumbo_Frame_9k),

    _R("Unknown",
    "2.5",
    CFG_METHOD_DEFAULT,
    (RX_DMA_BURST_512 << RxCfgDMAShift),
    0xff7e5880,
    Jumbo_Frame_1k)
};
#undef _R

#pragma mark --- public methods ---

OSDefineMetaClassAndStructors(LucyRTL8125, super)

/* IOService (or its superclass) methods. */

bool LucyRTL8125::init(OSDictionary *properties)
{
    bool result;
    
    result = super::init(properties);
    
    if (result) {
        workLoop = NULL;
        commandGate = NULL;
        pciDevice = NULL;
        mediumDict = NULL;
        txQueue = NULL;
        interruptSource = NULL;
        timerSource = NULL;
        netif = NULL;
        netStats = NULL;
        etherStats = NULL;
        baseMap = NULL;
        rxPool = NULL;
        txMbufCursor = NULL;
        rxBufArrayMem = NULL;
        txBufArrayMem = NULL;
        statBufDesc = NULL;
        statPhyAddr = (IOPhysicalAddress64)NULL;
        statData = NULL;
        rxPacketHead = NULL;
        rxPacketTail = NULL;
        rxPacketSize = 0;

        /* Initialize state flags. */
        stateFlags = 0;
        
        mtu = ETH_DATA_LEN;
        powerState = 0;
        //speed = 0;
        //duplex = DUPLEX_FULL;
        //autoneg = AUTONEG_ENABLE;
        //flowCtl = kFlowControlOff;
        //eeeCap = 0;
        memset(&linuxData, 0, sizeof(struct rtl8125_private));
        linuxData.mmio_addr = NULL;
        linuxData.aspm = 0;
        //linuxData.configEEE = 0;
        //linuxData.s0MagicPacket = 0;
        //linuxData.hwoptimize = 0;
        linuxData.DASH = 0;
        pciDeviceData.vendor = 0;
        pciDeviceData.device = 0;
        pciDeviceData.subsystem_vendor = 0;
        pciDeviceData.subsystem_device = 0;
        linuxData.pci_dev = &pciDeviceData;
        rtlChipInfos = &rtlChipInfo[0];
        //pollInterval2500 = 0;
        wolCapable = false;
        wolActive = false;
        enableTSO4 = false;
        enableTSO6 = false;
        useAppleVTD = false;
        pciPMCtrlOffset = 0;
        memset(fallBackMacAddr.bytes, 0, kIOEthernetAddressSize);
        nanoseconds_to_absolutetime(kStatDelayTime, &statDelay);
        nanoseconds_to_absolutetime(kTimerPeriod, &timerInterval);

#ifdef DEBUG_INTR
        lastRxIntrupts = lastTxIntrupts = lastTmrIntrupts = tmrInterrupts = 0;
#endif
    }
    
done:
    return result;
}

void LucyRTL8125::free()
{
    UInt32 i;
    
    DebugLog("free() ===>\n");
    
    if (workLoop) {
        if (interruptSource) {
            workLoop->removeEventSource(interruptSource);
            RELEASE(interruptSource);
        }
        if (timerSource) {
            workLoop->removeEventSource(timerSource);
            RELEASE(timerSource);
        }
        workLoop->release();
        workLoop = NULL;
    }
    RELEASE(commandGate);
    RELEASE(txQueue);
    RELEASE(mediumDict);
    
    for (i = MIDX_AUTO; i < MIDX_COUNT; i++)
        mediumTable[i] = NULL;

    RELEASE(baseMap);
    linuxData.mmio_addr = NULL;
    
    RELEASE(pciDevice);
    freeTxResources();
    freeRxResources();
    freeStatResources();
    
    DebugLog("free() <===\n");
    
    super::free();
}

bool LucyRTL8125::start(IOService *provider)
{
    bool result;
    
    result = super::start(provider);
    
    if (!result) {
        IOLog("IOEthernetController::start failed.\n");
        goto done;
    }
    clear_mask((__M_CAST_M | __PROMISC_M), &stateFlags);
    multicastFilter = 0;

    pciDevice = OSDynamicCast(IOPCIDevice, provider);
    
    if (!pciDevice) {
        IOLog("No provider.\n");
        goto done;
    }
    pciDevice->retain();
    
    if (!pciDevice->open(this)) {
        IOLog("Failed to open provider.\n");
        goto error_open;
    }
    mapper = IOMapper::copyMapperForDevice(pciDevice);

    getParams();
    
    if (!initPCIConfigSpace(pciDevice)) {
        goto error_cfg;
    }

    if (!rtl812xInit()) {
        IOLog("Failed to initialize chip.\n");
        goto error_cfg;
    }
    
    if (!setupMediumDict()) {
        IOLog("Failed to setup medium dictionary.\n");
        goto error_cfg;
    }
    commandGate = getCommandGate();
    
    if (!commandGate) {
        IOLog("getCommandGate() failed.\n");
        goto error_gate;
    }
    commandGate->retain();
    
    if (!setupTxResources()) {
        IOLog("Error allocating Tx resources.\n");
        goto error_dma1;
    }

    if (!setupRxResources()) {
        IOLog("Error allocating Rx resources.\n");
        goto error_dma2;
    }

    if (!setupStatResources()) {
        IOLog("Error allocating Stat resources.\n");
        goto error_dma3;
    }

    if (!initEventSources(provider)) {
        IOLog("initEventSources() failed.\n");
        goto error_src;
    }
    
    result = attachInterface(reinterpret_cast<IONetworkInterface**>(&netif));

    if (!result) {
        IOLog("attachInterface() failed.\n");
        goto error_src;
    }
    pciDevice->close(this);
    result = true;
    
done:
    return result;

error_src:
    freeStatResources();

error_dma3:
    freeRxResources();

error_dma2:
    freeTxResources();
    
error_dma1:
    RELEASE(commandGate);
        
error_gate:
    RELEASE(mediumDict);

error_cfg:
    pciDevice->close(this);
    
error_open:
    pciDevice->release();
    pciDevice = NULL;
    goto done;
}

void LucyRTL8125::stop(IOService *provider)
{
    UInt32 i;
    
    if (netif) {
        detachInterface(netif);
        netif = NULL;
    }
    if (workLoop) {
        if (interruptSource) {
            workLoop->removeEventSource(interruptSource);
            RELEASE(interruptSource);
        }
        if (timerSource) {
            workLoop->removeEventSource(timerSource);
            RELEASE(timerSource);
        }
        workLoop->release();
        workLoop = NULL;
    }
    RELEASE(commandGate);
    RELEASE(txQueue);
    RELEASE(mediumDict);
    
    for (i = MIDX_AUTO; i < MIDX_COUNT; i++)
        mediumTable[i] = NULL;

    freeStatResources();
    freeRxResources();
    freeTxResources();

    RELEASE(baseMap);
    linuxData.mmio_addr = NULL;

    RELEASE(pciDevice);
    
    super::stop(provider);
}

/* Power Management Support */
static IOPMPowerState powerStateArray[kPowerStateCount] =
{
    {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {1, kIOPMDeviceUsable, kIOPMPowerOn, kIOPMPowerOn, 0, 0, 0, 0, 0, 0, 0, 0}
};

IOReturn LucyRTL8125::registerWithPolicyMaker(IOService *policyMaker)
{
    DebugLog("registerWithPolicyMaker() ===>\n");
    
    powerState = kPowerStateOn;
    
    DebugLog("registerWithPolicyMaker() <===\n");

    return policyMaker->registerPowerDriver(this, powerStateArray, kPowerStateCount);
}

IOReturn LucyRTL8125::setPowerState(unsigned long powerStateOrdinal, IOService *policyMaker)
{
    IOReturn result = IOPMAckImplied;
    
    DebugLog("setPowerState() ===>\n");
        
    if (powerStateOrdinal == powerState) {
        DebugLog("Already in power state %lu.\n", powerStateOrdinal);
        goto done;
    }
    DebugLog("switching to power state %lu.\n", powerStateOrdinal);
    
    if (powerStateOrdinal == kPowerStateOff)
        commandGate->runAction(setPowerStateSleepAction);
    else
        commandGate->runAction(setPowerStateWakeAction);

    powerState = powerStateOrdinal;
    
done:
    DebugLog("setPowerState() <===\n");

    return result;
}

void LucyRTL8125::systemWillShutdown(IOOptionBits specifier)
{
    DebugLog("systemWillShutdown() ===>\n");
    
    if ((kIOMessageSystemWillPowerOff | kIOMessageSystemWillRestart) & specifier) {
        disable(netif);
        
        /* Restore the original MAC address. */
        rtl8125_rar_set(&linuxData, (UInt8 *)&origMacAddr.bytes);
    }
    
    DebugLog("systemWillShutdown() <===\n");

    /* Must call super shutdown or system will stall. */
    super::systemWillShutdown(specifier);
}

/* IONetworkController methods. */
IOReturn LucyRTL8125::enable(IONetworkInterface *netif)
{
    const IONetworkMedium *selectedMedium;
    IOReturn result = kIOReturnError;
    
    DebugLog("enable() ===>\n");

    if (test_bit(__ENABLED, &stateFlags)) {
        DebugLog("Interface already enabled.\n");
        result = kIOReturnSuccess;
        goto done;
    }
    if (!pciDevice || pciDevice->isOpen()) {
        IOLog("Unable to open PCI device.\n");
        goto done;
    }
    pciDevice->open(this);
    
    selectedMedium = getSelectedMedium();
    
    if (!selectedMedium) {
        DebugLog("No medium selected. Falling back to autonegotiation.\n");
        selectedMedium = mediumTable[MIDX_AUTO];
    }
    selectMedium(selectedMedium);
    rtl812xEnable();
    
    /* We have to enable the interrupt because we are using a msi interrupt. */
    interruptSource->enable();

    rxPacketHead = rxPacketTail = NULL;
    rxPacketSize = 0;
    txDescDoneCount = txDescDoneLast = 0;
    deadlockWarn = 0;
    set_bit(__ENABLED, &stateFlags);
    clear_bit(__POLL_MODE, &stateFlags);

    result = kIOReturnSuccess;
    
    DebugLog("enable() <===\n");

done:
    return result;
}

IOReturn LucyRTL8125::disable(IONetworkInterface *netif)
{
    UInt64 timeout;
    UInt64 delay;
    UInt64 now;
    UInt64 t;

    DebugLog("disable() ===>\n");
    
    if (!test_bit(__ENABLED, &stateFlags))
        goto done;
    
    netif->stopOutputThread();
    netif->flushOutputQueue();
    
    if (test_bit(__POLLING, &stateFlags)) {
        nanoseconds_to_absolutetime(5000, &delay);
        clock_get_uptime(&now);
        timeout = delay * 10;
        t = delay;

        while (test_bit(__POLLING, &stateFlags) && (t < timeout)) {
            clock_delay_until(now + t);
            t += delay;
        }
    }
    clear_mask((__ENABLED_M | __LINK_UP_M | __POLL_MODE_M | __POLLING_M), &stateFlags);

    timerSource->cancelTimeout();
    txDescDoneCount = txDescDoneLast = 0;

    /* Disable interrupt as we are using msi. */
    interruptSource->disable();

    rtl812xDisable();
    
    clearRxTxRings();
    
    if (pciDevice && pciDevice->isOpen())
        pciDevice->close(this);
        
    DebugLog("disable() <===\n");
    
done:
    return kIOReturnSuccess;
}

IOReturn LucyRTL8125::outputStart(IONetworkInterface *interface, IOOptionBits options )
{
    IOPhysicalSegment txSegments[kMaxSegs];
    mbuf_t m;
    RtlTxDesc *desc, *firstDesc;
    IOReturn result = kIOReturnNoResources;
    UInt32 cmd;
    UInt32 opts2;
    UInt32 offloadFlags;
    UInt32 mss;
    UInt32 len;
    UInt32 tcpOff;
    UInt32 opts1;
    UInt32 vlanTag;
    UInt32 numSegs;
    UInt32 lastSeg;
    UInt32 index;
    UInt32 i;
    
    //DebugLog("outputStart() ===>\n");
    
    if (!(test_mask((__ENABLED_M | __LINK_UP_M), &stateFlags)))  {
        DebugLog("Interface down. Dropping packets.\n");
        goto done;
    }
    while ((txNumFreeDesc > (kMaxSegs + 3)) && (interface->dequeueOutputPackets(1, &m, NULL, NULL, NULL) == kIOReturnSuccess)) {
        cmd = 0;
        opts2 = 0;

        /* Get the packet length. */
        len = (UInt32)mbuf_pkthdr_len(m);

        if (mbuf_get_tso_requested(m, &offloadFlags, &mss)) {
            DebugLog("mbuf_get_tso_requested() failed. Dropping packet.\n");
            freePacket(m);
            continue;
        }
        if (offloadFlags & (MBUF_TSO_IPV4 | MBUF_TSO_IPV6)) {
            if (offloadFlags & MBUF_TSO_IPV4) {
                if ((len - kMacHdrLen) > mtu) {
                    /*
                     * Fix the pseudo header checksum, get the
                     * TCP header size and set paylen.
                     */
                    prepareTSO4(m, &tcpOff, &mss);
                    
                    cmd = (GiantSendv4 | (tcpOff << GTTCPHO_SHIFT));
                    opts2 = ((mss & MSSMask) << MSSShift_8125);
                } else {
                    /*
                     * There is no need for a TSO4 operation as the packet
                     * can be sent in one frame.
                     */
                    offloadFlags = kChecksumTCP;
                    opts2 = (TxIPCS_C | TxTCPCS_C);
                }
            } else {
                if ((len - kMacHdrLen) > mtu) {
                    /* The pseudoheader checksum has to be adjusted first. */
                    prepareTSO6(m, &tcpOff, &mss);
                    
                    cmd = (GiantSendv6 | (tcpOff << GTTCPHO_SHIFT));
                    opts2 = ((mss & MSSMask) << MSSShift_8125);
                } else {
                    /*
                     * There is no need for a TSO6 operation as the packet
                     * can be sent in one frame.
                     */
                    offloadFlags = kChecksumTCPIPv6;
                    opts2 = (TxTCPCS_C | TxIPV6F_C | (((kMacHdrLen + kIPv6HdrLen) & TCPHO_MAX) << TCPHO_SHIFT));
                }
            }
        } else {
            /* We use mss as a dummy here because it isn't needed anymore. */
            mbuf_get_csum_requested(m, &offloadFlags, &mss);
            
            if (offloadFlags & kChecksumTCP)
                opts2 = (TxIPCS_C | TxTCPCS_C);
            else if (offloadFlags & kChecksumTCPIPv6)
                opts2 = (TxTCPCS_C | TxIPV6F_C | (((kMacHdrLen + kIPv6HdrLen) & TCPHO_MAX) << TCPHO_SHIFT));
            else if (offloadFlags & kChecksumUDP)
                opts2 = (TxIPCS_C | TxUDPCS_C);
            else if (offloadFlags & kChecksumUDPIPv6)
                opts2 = (TxUDPCS_C | TxIPV6F_C | (((kMacHdrLen + kIPv6HdrLen) & TCPHO_MAX) << TCPHO_SHIFT));
            else if (offloadFlags & kChecksumIP)
                opts2 = TxIPCS_C;
        }
        /* Finally get the physical segments. */
        if (useAppleVTD)
            numSegs = txMapPacket(m, txSegments, kMaxSegs);
        else
            numSegs = txMbufCursor->getPhysicalSegmentsWithCoalesce(m, txSegments, kMaxSegs);

        /* Alloc required number of descriptors. As the descriptor
         * which has been freed last must be considered to be still
         * in use we never fill the ring completely but leave at
         * least one unused.
         */
        if (!numSegs) {
            DebugLog("getPhysicalSegmentsWithCoalesce() failed. Dropping packet.\n");
            freePacket(m);
            continue;
        }
        OSAddAtomic(-numSegs, &txNumFreeDesc);
        index = txNextDescIndex;
        txNextDescIndex = (txNextDescIndex + numSegs) & kTxDescMask;
        txTailPtr0 += numSegs;
        firstDesc = &txDescArray[index];
        lastSeg = numSegs - 1;
        
        /* Next fill in the VLAN tag. */
        opts2 |= (getVlanTagDemand(m, &vlanTag)) ? (OSSwapInt16(vlanTag) | TxVlanTag) : 0;
        
        /* And finally fill in the descriptors. */
        for (i = 0; i < numSegs; i++) {
            desc = &txDescArray[index];
            opts1 = (((UInt32)txSegments[i].length) | cmd);
            opts1 |= (i == 0) ? FirstFrag : DescOwn;
            
            if (i == lastSeg) {
                opts1 |= LastFrag;
                txMbufArray[index] = m;
            } else {
                txMbufArray[index] = NULL;
            }
            if (index == kTxLastDesc)
                opts1 |= RingEnd;
            
            desc->addr = OSSwapHostToLittleInt64(txSegments[i].location);
            desc->opts2 = OSSwapHostToLittleInt32(opts2);
            desc->opts1 = OSSwapHostToLittleInt32(opts1);
            
            //DebugLog("opts1=0x%x, opts2=0x%x, addr=0x%llx, len=0x%llx\n", opts1, opts2, txSegments[i].location, txSegments[i].length);
            ++index &= kTxDescMask;
        }
        firstDesc->opts1 |= DescOwn;
    }
    /* Update tail pointer. */
    rtl812xDoorbell(&linuxData, txTailPtr0);

    result = (txNumFreeDesc > (kMaxSegs + 3)) ? kIOReturnSuccess : kIOReturnNoResources;
    
done:
    //DebugLog("outputStart() <===\n");
    
    return result;
}

void LucyRTL8125::getPacketBufferConstraints(IOPacketBufferConstraints *constraints) const
{
    DebugLog("getPacketBufferConstraints() ===>\n");

    constraints->alignStart = kIOPacketBufferAlign1;
    constraints->alignLength = kIOPacketBufferAlign1;
    
    DebugLog("getPacketBufferConstraints() <===\n");
}

IOOutputQueue* LucyRTL8125::createOutputQueue()
{
    DebugLog("createOutputQueue() ===>\n");
    
    DebugLog("createOutputQueue() <===\n");

    return IOBasicOutputQueue::withTarget(this);
}

const OSString* LucyRTL8125::newVendorString() const
{
    DebugLog("newVendorString() ===>\n");
    
    DebugLog("newVendorString() <===\n");

    return OSString::withCString("Realtek");
}

const OSString* LucyRTL8125::newModelString() const
{
    DebugLog("newModelString() ===>\n");
    DebugLog("newModelString() <===\n");
    
    return OSString::withCString(rtlChipInfo[linuxData.chipset].name);
}

bool LucyRTL8125::configureInterface(IONetworkInterface *interface)
{
    char modelName[kNameLenght];
    IONetworkData *data;
    IOReturn error;
    bool result;

    DebugLog("configureInterface() ===>\n");

    result = super::configureInterface(interface);
    
    if (!result)
        goto done;
    
    /* Get the generic network statistics structure. */
    data = interface->getParameter(kIONetworkStatsKey);
    
    if (data) {
        netStats = (IONetworkStats *)data->getBuffer();
        
        if (!netStats) {
            IOLog("Error getting IONetworkStats\n.");
            result = false;
            goto done;
        }
    }
    /* Get the Ethernet statistics structure. */
    data = interface->getParameter(kIOEthernetStatsKey);
    
    if (data) {
        etherStats = (IOEthernetStats *)data->getBuffer();
        
        if (!etherStats) {
            IOLog("Error getting IOEthernetStats\n.");
            result = false;
            goto done;
        }
    }
    error = interface->configureOutputPullModel((kNumTxDesc/2), 0, 0, IONetworkInterface::kOutputPacketSchedulingModelNormal);
    
    if (error != kIOReturnSuccess) {
        IOLog("configureOutputPullModel() failed\n.");
        result = false;
        goto done;
    }
    error = interface->configureInputPacketPolling(kNumRxDesc, 0);
    
    if (error != kIOReturnSuccess) {
        IOLog("configureInputPacketPolling() failed\n.");
        result = false;
        goto done;
    }
    snprintf(modelName, kNameLenght, "Realtek %s PCIe %sGbit Ethernet", rtlChipInfo[linuxData.chipset].name, rtlChipInfo[linuxData.chipset].speed_name);
    setProperty("model", modelName);
    
    DebugLog("configureInterface() <===\n");

done:
    return result;
}

bool LucyRTL8125::createWorkLoop()
{
    DebugLog("createWorkLoop() ===>\n");
    
    workLoop = IOWorkLoop::workLoop();
    
    DebugLog("createWorkLoop() <===\n");

    return workLoop ? true : false;
}

IOWorkLoop* LucyRTL8125::getWorkLoop() const
{
    DebugLog("getWorkLoop() ===>\n");
    
    DebugLog("getWorkLoop() <===\n");

    return workLoop;
}

/* Methods inherited from IOEthernetController. */
IOReturn LucyRTL8125::getHardwareAddress(IOEthernetAddress *addr)
{
    IOReturn result = kIOReturnError;
    
    DebugLog("getHardwareAddress() ===>\n");
    
    if (addr) {
        bcopy(&currMacAddr.bytes, addr->bytes, kIOEthernetAddressSize);
        result = kIOReturnSuccess;
    }
    
    DebugLog("getHardwareAddress() <===\n");

    return result;
}

IOReturn LucyRTL8125::setPromiscuousMode(bool active)
{
    struct rtl8125_private *tp = &linuxData;
    UInt32 *filterAddr = (UInt32 *)&multicastFilter;
    UInt32 mcFilter[2];
    UInt32 rxMode;

    DebugLog("setPromiscuousMode() ===>\n");
    
    if (active) {
        DebugLog("Promiscuous mode enabled.\n");
        rxMode = (AcceptBroadcast | AcceptMulticast | AcceptMyPhys | AcceptAllPhys);
        mcFilter[1] = mcFilter[0] = 0xffffffff;
    } else {
        DebugLog("Promiscuous mode disabled.\n");
        rxMode = (AcceptBroadcast | AcceptMulticast | AcceptMyPhys);
        mcFilter[0] = *filterAddr++;
        mcFilter[1] = *filterAddr;
    }
    rxMode |= tp->rtl8125_rx_config | (RTL_R32(tp, RxConfig) & rtlChipInfos[tp->chipset].RxConfigMask);
    RTL_W32(tp, RxConfig, rxMode);
    RTL_W32(tp, MAR0, mcFilter[0]);
    RTL_W32(tp, MAR1, mcFilter[1]);

    if (active)
        set_bit(__PROMISC, &stateFlags);
    else
        clear_bit(__PROMISC, &stateFlags);

    DebugLog("setPromiscuousMode() <===\n");

    return kIOReturnSuccess;
}

IOReturn LucyRTL8125::setMulticastMode(bool active)
{
    struct rtl8125_private *tp = &linuxData;
    UInt32 *filterAddr = (UInt32 *)&multicastFilter;
    UInt32 mcFilter[2];
    UInt32 rxMode;

    DebugLog("setMulticastMode() ===>\n");
    
    if (active) {
        rxMode = (AcceptBroadcast | AcceptMulticast | AcceptMyPhys);
        mcFilter[0] = *filterAddr++;
        mcFilter[1] = *filterAddr;
    } else{
        rxMode = (AcceptBroadcast | AcceptMyPhys);
        mcFilter[1] = mcFilter[0] = 0;
    }
    rxMode |= tp->rtl8125_rx_config | (RTL_R32(tp, RxConfig) & rtlChipInfos[tp->chipset].RxConfigMask);
    RTL_W32(tp, RxConfig, rxMode);
    RTL_W32(tp, MAR0, mcFilter[0]);
    RTL_W32(tp, MAR1, mcFilter[1]);
    
    if (active)
        set_bit(__M_CAST, &stateFlags);
    else
        clear_bit(__M_CAST, &stateFlags);

    DebugLog("setMulticastMode() <===\n");
    
    return kIOReturnSuccess;
}

IOReturn LucyRTL8125::setMulticastList(IOEthernetAddress *addrs, UInt32 count)
{
    struct rtl8125_private *tp = &linuxData;
    UInt64 filter = 0;
    UInt32 *filterAddr = (UInt32 *)&multicastFilter;
    UInt32 i, bitNumber;
    
    DebugLog("setMulticastList() ===>\n");
    
    if (count <= kMCFilterLimit) {
        for (i = 0; i < count; i++, addrs++) {
            bitNumber = ether_crc(6, reinterpret_cast<unsigned char *>(addrs)) >> 26;
            filter |= (1ULL << (bitNumber & 0x3f));
        }
        multicastFilter = OSSwapInt64(filter);
    } else {
        multicastFilter = 0xffffffffffffffff;
    }
    RTL_W32(tp, MAR0, *filterAddr++);
    RTL_W32(tp, MAR1, *filterAddr);

    DebugLog("setMulticastList() <===\n");

    return kIOReturnSuccess;
}

IOReturn LucyRTL8125::getChecksumSupport(UInt32 *checksumMask, UInt32 checksumFamily, bool isOutput)
{
    IOReturn result = kIOReturnUnsupported;

    DebugLog("getChecksumSupport() ===>\n");

    if ((checksumFamily == kChecksumFamilyTCPIP) && checksumMask) {
        if (isOutput) {
            *checksumMask = (kChecksumTCP | kChecksumUDP | kChecksumIP | kChecksumTCPIPv6 | kChecksumUDPIPv6);
        } else {
            *checksumMask = (kChecksumTCP | kChecksumUDP | kChecksumIP | kChecksumTCPIPv6 | kChecksumUDPIPv6);
        }
        result = kIOReturnSuccess;
    }
    DebugLog("getChecksumSupport() <===\n");

    return result;
}

UInt32 LucyRTL8125::getFeatures() const
{
    UInt32 features = (kIONetworkFeatureMultiPages | kIONetworkFeatureHardwareVlan);
    
    DebugLog("getFeatures() ===>\n");
    
    if (enableTSO4)
        features |= kIONetworkFeatureTSOIPv4;
    
    if (enableTSO6)
        features |= kIONetworkFeatureTSOIPv6;
    
    DebugLog("getFeatures() <===\n");
    
    return features;
}

IOReturn LucyRTL8125::setWakeOnMagicPacket(bool active)
{
    IOReturn result = kIOReturnUnsupported;

    DebugLog("setWakeOnMagicPacket() ===>\n");

    if (wolCapable) {
        linuxData.wol_enabled = active ? WOL_ENABLED : WOL_DISABLED;
        wolActive = active;
        
        DebugLog("WakeOnMagicPacket %s.\n", active ? "enabled" : "disabled");

        result = kIOReturnSuccess;
    }
    
    DebugLog("setWakeOnMagicPacket() <===\n");

    return result;
}

IOReturn LucyRTL8125::getPacketFilters(const OSSymbol *group, UInt32 *filters) const
{
    IOReturn result = kIOReturnSuccess;

    DebugLog("getPacketFilters() ===>\n");

    if ((group == gIOEthernetWakeOnLANFilterGroup) && wolCapable) {
        *filters = kIOEthernetWakeOnMagicPacket;
        DebugLog("kIOEthernetWakeOnMagicPacket added to filters.\n");
    } else {
        result = super::getPacketFilters(group, filters);
    }
    
    DebugLog("getPacketFilters() <===\n");

    return result;
}

IOReturn LucyRTL8125::setHardwareAddress(const IOEthernetAddress *addr)
{
    IOReturn result = kIOReturnError;
    
    DebugLog("setHardwareAddress() ===>\n");
    
    if (addr) {
        bcopy(addr->bytes, &currMacAddr.bytes, kIOEthernetAddressSize);
        rtl8125_rar_set(&linuxData, (UInt8 *)&currMacAddr.bytes);
        result = kIOReturnSuccess;
    }
    
    DebugLog("setHardwareAddress() <===\n");
    
    return result;
}

IOReturn LucyRTL8125::selectMedium(const IONetworkMedium *medium)
{
    struct rtl8125_private *tp = &linuxData;
    IOReturn result = kIOReturnSuccess;
    UInt32 index;
    
    DebugLog("selectMedium() ===>\n");
    
    if (medium) {
        index = medium->getIndex();
        
        rtl812xMedium2Adv(tp, index);
        setCurrentMedium(medium);
        setLinkDown();
    }
    DebugLog("selectMedium() <===\n");
    
done:
    return result;
}

#pragma mark --- jumbo frame support methods ---

IOReturn LucyRTL8125::getMaxPacketSize(UInt32 * maxSize) const
{
    DebugLog("getMaxPacketSize() ===>\n");
        
    *maxSize = kMaxPacketSize;
    
    DebugLog("maxSize: %u, version_major: %u\n", *maxSize, version_major);

    DebugLog("getMaxPacketSize() <===\n");
    
    return kIOReturnSuccess;
}

IOReturn LucyRTL8125::setMaxPacketSize(UInt32 maxSize)
{
    struct rtl8125_private *tp = &linuxData;
    IOReturn result = kIOReturnError;

    DebugLog("setMaxPacketSize() ===>\n");
    
    if (maxSize <= kMaxPacketSize) {
        mtu = maxSize - (VLAN_ETH_HLEN);
        DebugLog("maxSize: %u, mtu: %u\n", maxSize, mtu);
        
        /* Adjust maximum rx size. */
        tp->rms = mtu + VLAN_ETH_HLEN + ETH_FCS_LEN;
        
        rtl812xSetOffloadFeatures(mtu <= MSS_MAX);

        /* Force reinitialization. */
        setLinkDown();
        timerSource->cancelTimeout();
        
        tp->eee.tx_lpi_timer = mtu + ETH_HLEN + 0x20;
        rtl812xRestart();
        
        result = kIOReturnSuccess;
    }
    
    DebugLog("setMaxPacketSize() <===\n");
    
    return result;
}

#pragma mark --- common interrupt methods ---

void LucyRTL8125::txInterrupt()
{
    struct rtl8125_private *tp = &linuxData;
    mbuf_t m;
    UInt32 nextClosePtr = rtl812xGetHwCloPtr(tp);
    UInt32 oldDirtyIndex = txDirtyDescIndex;
    UInt32 numDone;

    numDone = ((nextClosePtr - txClosePtr0) & tp->MaxTxDescPtrMask);

#ifdef DEBUG_INTR
    DebugLog("txInterrupt() numDone: %u.\n", numDone);
#endif  /* DEBUG_INTR */

    txClosePtr0 = nextClosePtr;

    while (numDone-- > 0) {
        m = txMbufArray[txDirtyDescIndex];
        txMbufArray[txDirtyDescIndex] = NULL;

        if (m) {
            if (useAppleVTD)
                txUnmapPacket();

            freePacket(m, kDelayFree);
        }
        txDescDoneCount++;
        OSIncrementAtomic(&txNumFreeDesc);
        ++txDirtyDescIndex &= kTxDescMask;
    }
    if (oldDirtyIndex != txDirtyDescIndex) {
        if (txNumFreeDesc > kTxQueueWakeTreshhold)
            netif->signalOutputThread();
        
        releaseFreePackets();
    }
}

UInt32 LucyRTL8125::rxInterrupt(IONetworkInterface *interface, uint32_t maxCount, IOMbufQueue *pollQueue, void *context)
{
    RtlRxDesc *desc = &rxDescArray[rxNextDescIndex];
    mbuf_t bufPkt, newPkt;
    UInt64 addr;
    UInt64 word1;
    UInt32 descStatus1, descStatus2;
    SInt32 pktSize;
    UInt32 goodPkts = 0;
    bool replaced;
    
    while (!((descStatus1 = OSSwapLittleToHostInt32(desc->cmd.opts1)) & DescOwn) && (goodPkts < maxCount)) {
        word1 = (rxNextDescIndex == kRxLastDesc) ? (kRxBufferSize | DescOwn | RingEnd) : (kRxBufferSize | DescOwn);
        addr = rxBufArray[rxNextDescIndex].phyAddr;

        /* Drop packets with receive errors. */
        if (unlikely(descStatus1 & RxRES)) {
            DebugLog("Rx error.\n");
            
            if (descStatus1 & (RxRWT | RxRUNT))
                etherStats->dot3StatsEntry.frameTooLongs++;

            if (descStatus1 & RxCRC)
                etherStats->dot3StatsEntry.fcsErrors++;

            discardPacketFragment();
            goto nextDesc;
        }
        
        descStatus2 = OSSwapLittleToHostInt32(desc->cmd.opts2);
        pktSize = (descStatus1 & 0x1fff);
        bufPkt = rxBufArray[rxNextDescIndex].mbuf;
        //DebugLog("rxInterrupt(): descStatus1=0x%x, descStatus2=0x%x, pktSize=%u\n", descStatus1, descStatus2, pktSize);
        
        newPkt = rxPool->replaceOrCopyPacket(&bufPkt, pktSize, &replaced);
        
        if (unlikely(!newPkt)) {
            /*
             * Allocation of a new packet failed so that we must leave the
             * original packet in place.
             */
            DebugLog("replaceOrCopyPacket() failed.\n");
            etherStats->dot3RxExtraEntry.resourceErrors++;
            discardPacketFragment();
            goto nextDesc;
        }
handle_pkt:
        /* If the packet was replaced we have to update the descriptor's buffer address. */
        if (replaced) {
            if (unlikely(mbuf_next(bufPkt) != NULL)) {
                DebugLog("getPhysicalSegment() failed.\n");
                etherStats->dot3RxExtraEntry.resourceErrors++;
                discardPacketFragment();
                mbuf_freem_list(bufPkt);
                goto nextDesc;
            }
            rxBufArray[rxNextDescIndex].mbuf = bufPkt;
            addr = mbuf_data_to_physical(mbuf_datastart(bufPkt));
            rxBufArray[rxNextDescIndex].phyAddr = addr;
        }
        if (descStatus1 & LastFrag) {
            pktSize -= kIOEthernetCRCSize;
            
            if (rxPacketHead) {
                if (pktSize > 0) {
                    /* This is the last buffer of a jumbo frame. */
                    mbuf_setlen(newPkt, pktSize);

                    mbuf_setflags_mask(newPkt, 0, MBUF_PKTHDR);
                    mbuf_setnext(rxPacketTail, newPkt);
                    
                    rxPacketTail = newPkt;
                } else {
                    /*
                     * The last fragment consists only of the FCS or a part
                     * of it, so that we can drop it and adjust the packet
                     * length to exclude the FCS.
                     */
                    DebugLog("Packet size: %d. Dropping!\n", pktSize);
                    mbuf_free(newPkt);
                    mbuf_adjustlen(rxPacketTail, pktSize);
                }
                rxPacketSize += pktSize;
            } else {
                /*
                 * We've got a complete packet in one buffer.
                 * It can be enqueued directly.
                 */
                mbuf_setlen(newPkt, pktSize);

                rxPacketHead = newPkt;
                rxPacketSize = pktSize;
            }
            getChecksumResult(newPkt, descStatus1, descStatus2);
            
            /* Also get the VLAN tag if there is any. */
            if (descStatus2 & RxVlanTag)
                setVlanTag(rxPacketHead, OSSwapInt16(descStatus2 & 0xffff));
            
            mbuf_pkthdr_setlen(rxPacketHead, rxPacketSize);
            interface->enqueueInputPacket(rxPacketHead, pollQueue);
            
            rxPacketHead = rxPacketTail = NULL;
            rxPacketSize = 0;
            
            goodPkts++;
        } else {
            mbuf_setlen(newPkt, pktSize);

            if (rxPacketHead) {
                /* We are in the middle of a jumbo frame. */
                mbuf_setflags_mask(newPkt, 0, MBUF_PKTHDR);
                mbuf_setnext(rxPacketTail, newPkt);
                
                rxPacketTail = newPkt;
                rxPacketSize += pktSize;
            } else {
                /* This is the first buffer of a jumbo frame. */
                rxPacketHead = rxPacketTail = newPkt;
                rxPacketSize = pktSize;
            }
        }

        /* Finally update the descriptor and get the next one to examine. */
    nextDesc:
        desc->buf.addr = OSSwapHostToLittleInt64(addr);
        desc->buf.blen = OSSwapHostToLittleInt64(word1);

        ++rxNextDescIndex &= kRxDescMask;
        desc = &rxDescArray[rxNextDescIndex];
    }
    return goodPkts;
}

void LucyRTL8125::rtl812xCheckLinkStatus(struct rtl8125_private *tp)
{
    UInt64 now;
    UInt32 status;
    
    status = RTL_R32(tp, PHYstatus);
    
    if ((status == 0xffffffff) || !(status & LinkStatus)) {
        rtl812xLinkDownPatch(tp);
        
        /* Stop watchdog and statistics updates. */
        timerSource->cancelTimeout();
        setLinkDown();
        
        clearRxTxRings();
    } else {
        /* Get EEE mode. */
        rtl812xGetEEEMode(tp);
        
        /* Get link speed, duplex and flow-control mode. */
        if (status & (TxFlowCtrl | RxFlowCtrl)) {
            tp->fcpause = rtl8125_fc_full;
        } else {
            tp->fcpause = rtl8125_fc_none;
        }
        if (status & _5000bpsF) {
            tp->speed = SPEED_5000;
            tp->duplex = DUPLEX_FULL;
        } else if (status & (_2500bpsF | _5000bpsL)) {
            tp->speed = SPEED_2500;
            tp->duplex = DUPLEX_FULL;
        } else if (status & (_1000bpsF | _2500bpsL | _1000bpsL)) {
                tp->speed = SPEED_1000;
                tp->duplex = DUPLEX_FULL;
        } else if (status & _100bps) {
            tp->speed = SPEED_100;
            
            if (status & FullDup) {
                tp->duplex = DUPLEX_FULL;
            } else {
                tp->duplex = DUPLEX_HALF;
            }
        } else {
            tp->speed = SPEED_10;
            
            if (status & FullDup) {
                tp->duplex = DUPLEX_FULL;
            } else {
                tp->duplex = DUPLEX_HALF;
            }
        }
        rtl812xLinkOnPatch(tp);

        setLinkUp();
        clock_get_uptime(&now);
        timerSource->wakeAtTime(now + timerInterval);
    }
}
/*
void LucyRTL8125::checkLinkStatus()
{
    struct rtl8125_private *tp = &linuxData;
    UInt64 now;
    UInt16 currLinkState;
    
    DebugLog("Link change interrupt: Check link status.\n");

    currLinkState = RTL_R16(tp, PHYstatus);
    
    if (currLinkState & LinkStatus) {
        // Get EEE mode.
        eeeMode = getEEEMode();
        
        // Get link speed, duplex and flow-control mode.
        if (currLinkState & (TxFlowCtrl | RxFlowCtrl)) {
            flowCtl = kFlowControlOn;
        } else {
            flowCtl = kFlowControlOff;
        }
        if (currLinkState & _2500bpsF) {
            speed = SPEED_2500;
            duplex = DUPLEX_FULL;
        } else if (currLinkState & _1000bpsF) {
                speed = SPEED_1000;
                duplex = DUPLEX_FULL;
        } else if (currLinkState & _100bps) {
            speed = SPEED_100;
            
            if (currLinkState & FullDup) {
                duplex = DUPLEX_FULL;
            } else {
                duplex = DUPLEX_HALF;
            }
        } else {
            speed = SPEED_10;
            
            if (currLinkState & FullDup) {
                duplex = DUPLEX_FULL;
            } else {
                duplex = DUPLEX_HALF;
            }
        }
        setupRTL8125();
        
        if (tp->mcfg == CFG_METHOD_2) {
            if (RTL_R16(tp, PHYstatus) & FullDup)
                RTL_W32(tp, TxConfig, (RTL_R32(tp, TxConfig) | (BIT_24 | BIT_25)) & ~BIT_19);
            else
                RTL_W32(tp, TxConfig, (RTL_R32(tp, TxConfig) | BIT_25) & ~(BIT_19 | BIT_24));
        }

        if ((tp->mcfg == CFG_METHOD_2 || tp->mcfg == CFG_METHOD_3 ||
             tp->mcfg == CFG_METHOD_4 || tp->mcfg == CFG_METHOD_5) &&
            (RTL_R16(tp, PHYstatus) & _10bps))
                rtl8125_enable_eee_plus(tp);

        setLinkUp();
        clock_get_uptime(&now);
        timerSource->wakeAtTime(now + timerInterval);

        rtl8125_mdio_write(tp, 0x1F, 0x0000);
        linuxData.phy_reg_anlpar = rtl8125_mdio_read(tp, MII_LPA);
    } else {
        tp->phy_reg_anlpar = 0;

        if (tp->mcfg == CFG_METHOD_2 ||
            tp->mcfg == CFG_METHOD_3 ||
            tp->mcfg == CFG_METHOD_4 ||
            tp->mcfg == CFG_METHOD_5)
                rtl8125_disable_eee_plus(tp);

        // Stop watchdog and statistics updates.
        timerSource->cancelTimeout();
        setLinkDown();
    }
}
*/
void LucyRTL8125::interruptOccurred(OSObject *client, IOInterruptEventSource *src, int count)
{
    struct rtl8125_private *tp = &linuxData;
    UInt32 packets;
    UInt32 status;
    
    status = RTL_R32(tp, ISR0_8125);
    
    //DebugLog("interruptHandler: status = 0x%x.\n", status);

    /* hotplug/major error/no more work/shared irq */
    if ((status == 0xFFFFFFFF) || !status)
        goto done;
    
    RTL_W32(tp, IMR0_8125, 0x0000);
    RTL_W32(tp, ISR0_8125, (status & ~RxFIFOOver));

    if (!test_bit(__POLL_MODE, &stateFlags) &&
        !test_and_set_bit(__POLLING, &stateFlags)) {
        /* Rx interrupt */
        if (status & (RxOK | RxDescUnavail)) {
            packets = rxInterrupt(netif, kNumRxDesc, NULL, NULL);
            
            if (packets)
                netif->flushInputQueue();
            
            etherStats->dot3RxExtraEntry.interrupts++;
        }
        /* Tx interrupt */
        if (status & (TxOK | RxOK | PCSTimeout)) {
            txInterrupt();
            
            if (status & TxOK)
                etherStats->dot3TxExtraEntry.interrupts++;
        }
        if (status & (TxOK | RxOK)) {
            RTL_W32(tp, TIMER_INT0_8125, 0x5000);
            RTL_W32(tp, TCTR0_8125, 0x5000);
            intrMask = intrMaskTimer;
        } else if (status & PCSTimeout) {
            RTL_W32(tp, TIMER_INT0_8125, 0x0000);
            intrMask = intrMaskRxTx;
        }
#ifdef DEBUG_INTR
        if (status & PCSTimeout)
            tmrInterrupts++;
#endif
        
        clear_bit(__POLLING, &stateFlags);
    }
    if (status & LinkChg) {
        rtl812xCheckLinkStatus(tp);
        //checkLinkStatus();
        RTL_W32(tp, TIMER_INT0_8125, 0x000);
        intrMask = intrMaskRxTx;
    }
done:
    RTL_W32(tp, IMR0_8125, intrMask);
}

bool LucyRTL8125::txHangCheck()
{
    struct rtl8125_private *tp = &linuxData;
    bool deadlock = false;
    
    if ((txDescDoneCount == txDescDoneLast) && (txNumFreeDesc < kNumTxDesc)) {
        if (++deadlockWarn == kTxCheckTreshhold) {
            /* Some members of the RTL8125 family seem to be prone to lose transmitter rinterrupts.
             * In order to avoid false positives when trying to detect transmitter deadlocks, check
             * the transmitter ring once for completed descriptors before we assume a deadlock.
             */
            DebugLog("Warning: Tx timeout, ISR0=0x%x, IMR0=0x%x, polling=%u.\n", RTL_R32(tp, ISR0_8125),
                     RTL_R32(tp, IMR0_8125), test_bit(__POLL_MODE, &stateFlags));
            etherStats->dot3TxExtraEntry.timeouts++;
            txInterrupt();
        } else if (deadlockWarn >= kTxDeadlockTreshhold) {
#ifdef DEBUG
            UInt32 i, index;
            
            for (i = 0; i < 10; i++) {
                index = ((txDirtyDescIndex - 1 + i) & kTxDescMask);
                IOLog("desc[%u]: opts1=0x%x, opts2=0x%x, addr=0x%llx.\n", index,
                      txDescArray[index].opts1, txDescArray[index].opts2, txDescArray[index].addr);
            }
#endif
            IOLog("Tx stalled? Resetting chipset. ISR0=0x%x, IMR0=0x%x.\n", RTL_R32(tp, ISR0_8125),
                  RTL_R32(tp, IMR0_8125));
            etherStats->dot3TxExtraEntry.resets++;
            rtl812xRestart();
            deadlock = true;
        }
    } else {
        deadlockWarn = 0;
    }
    return deadlock;
}

#pragma mark --- rx poll methods ---

IOReturn LucyRTL8125::setInputPacketPollingEnable(IONetworkInterface *interface, bool enabled)
{
    //DebugLog("setInputPacketPollingEnable() ===>\n");

    if (test_bit(__ENABLED, &stateFlags)) {
        if (enabled) {
            set_bit(__POLL_MODE, &stateFlags);

            intrMask = intrMaskPoll;
        } else {
            clear_bit(__POLL_MODE, &stateFlags);

            intrMask = intrMaskRxTx;
        }
        RTL_W32(&linuxData, IMR0_8125, intrMask);
    }
    DebugLog("Input polling %s.\n", enabled ? "enabled" : "disabled");

    //DebugLog("setInputPacketPollingEnable() <===\n");
    
    return kIOReturnSuccess;
}

void LucyRTL8125::pollInputPackets(IONetworkInterface *interface, uint32_t maxCount, IOMbufQueue *pollQueue, void *context )
{
    //DebugLog("pollInputPackets() ===>\n");
    
    if (test_bit(__POLL_MODE, &stateFlags) &&
        !test_and_set_bit(__POLLING, &stateFlags)) {

        if (useAppleVTD)
            rxInterruptVTD(interface, maxCount, pollQueue, context);
        else
            rxInterrupt(interface, maxCount, pollQueue, context);

        /* Finally cleanup the transmitter ring. */
        txInterrupt();
        
        clear_bit(__POLLING, &stateFlags);
    }
    //DebugLog("pollInputPackets() <===\n");
}

#pragma mark --- hardware specific methods ---

void LucyRTL8125::getChecksumResult(mbuf_t m, UInt32 status1, UInt32 status2)
{
    mbuf_csum_performed_flags_t performed = 0;
    UInt32 value = 0;

    if ((status2 & RxV4F) && !(status1 & RxIPF))
        performed |= (MBUF_CSUM_DID_IP | MBUF_CSUM_IP_GOOD);

    if (((status1 & RxTCPT) && !(status1 & RxTCPF)) ||
        ((status1 & RxUDPT) && !(status1 & RxUDPF))) {
        performed |= (MBUF_CSUM_DID_DATA | MBUF_CSUM_PSEUDO_HDR);
        value = 0xffff; // fake a valid checksum value
    }
    if (performed)
        mbuf_set_csum_performed(m, performed, value);
}

static const char* eeeNames[kEEETypeCount] = {
    "",
    ", energy-efficient-ethernet"
};

void LucyRTL8125::setLinkUp()
{
    struct rtl8125_private *tp = &linuxData;
    const char *speedName;
    const char *duplexName;
    const char *flowName;
    const char *eeeName;
    UInt64 mediumSpeed;
    UInt32 mediumIndex = MIDX_AUTO;
    UInt32 spd = tp->speed;
    UInt32 fc = tp->fcpause;
    bool eee;
    
    eee = tp->eee.eee_active;
    eeeName = eeeNames[kEEETypeNo];

    /* Get link speed, duplex and flow-control mode. */
    if (fc == rtl8125_fc_full) {
        flowName = onFlowName;
    } else {
        flowName = offFlowName;
    }
    if (spd == SPEED_5000) {
        mediumSpeed = kSpeed5000MBit;
        speedName = speed5GName;
        duplexName = duplexFullName;
       
        if (fc == rtl8125_fc_full) {
            if (eee) {
                mediumIndex = MIDX_5000FDFC_EEE;
                eeeName = eeeNames[kEEETypeYes];
            } else {
                mediumIndex = MIDX_5000FDFC;
                eeeName = eeeNames[kEEETypeNo];
            }
        } else {
            if (eee) {
                mediumIndex = MIDX_5000FD_EEE;
                eeeName = eeeNames[kEEETypeYes];
            } else {
                mediumIndex = MIDX_5000FD;
                eeeName = eeeNames[kEEETypeNo];
            }
        }
    } else if (spd == SPEED_2500) {
        mediumSpeed = kSpeed2500MBit;
        speedName = speed25GName;
        duplexName = duplexFullName;
       
        if (fc == rtl8125_fc_full) {
            if (eee) {
                mediumIndex = MIDX_2500FDFC_EEE;
                eeeName = eeeNames[kEEETypeYes];
            } else {
                mediumIndex = MIDX_2500FDFC;
                eeeName = eeeNames[kEEETypeNo];
            }
        } else {
            if (eee) {
                mediumIndex = MIDX_2500FD_EEE;
                eeeName = eeeNames[kEEETypeYes];
            } else {
                mediumIndex = MIDX_2500FD;
                eeeName = eeeNames[kEEETypeNo];
            }
        }
    } else if (spd == SPEED_1000) {
        mediumSpeed = kSpeed1000MBit;
        speedName = speed1GName;
        duplexName = duplexFullName;
       
        if (fc == rtl8125_fc_full) {
            if (eee) {
                mediumIndex = MIDX_1000FDFC_EEE;
                eeeName = eeeNames[kEEETypeYes];
            } else {
                mediumIndex = MIDX_1000FDFC;
            }
        } else {
            if (eee) {
                mediumIndex = MIDX_1000FD_EEE;
                eeeName = eeeNames[kEEETypeYes];
            } else {
                mediumIndex = MIDX_1000FD;
            }
        }
    } else if (spd == SPEED_100) {
        mediumSpeed = kSpeed100MBit;
        speedName = speed100MName;
        
        if (tp->duplex == DUPLEX_FULL) {
            duplexName = duplexFullName;
            
            if (fc == rtl8125_fc_full) {
                if (eee) {
                    mediumIndex =  MIDX_100FDFC_EEE;
                    eeeName = eeeNames[kEEETypeYes];
                } else {
                    mediumIndex = MIDX_100FDFC;
                }
            } else {
                if (eee) {
                    mediumIndex =  MIDX_100FD_EEE;
                    eeeName = eeeNames[kEEETypeYes];
                } else {
                    mediumIndex = MIDX_100FD;
                }
            }
        } else {
            mediumIndex = MIDX_100HD;
            duplexName = duplexHalfName;
        }
    } else {
        mediumSpeed = kSpeed10MBit;
        speedName = speed10MName;
        
        if (tp->duplex == DUPLEX_FULL) {
            mediumIndex = MIDX_10FD;
            duplexName = duplexFullName;
        } else {
            mediumIndex = MIDX_10HD;
            duplexName = duplexHalfName;
        }
    }
    rxPacketHead = rxPacketTail = NULL;
    rxPacketSize = 0;

    /* Start hardware. */
    RTL_W8(tp, ChipCmd, CmdTxEnb | CmdRxEnb);

    set_bit(__LINK_UP, &stateFlags);
    setLinkStatus(kIONetworkLinkValid | kIONetworkLinkActive, mediumTable[mediumIndex], mediumSpeed, NULL);

    /* Start output thread, statistics update and watchdog. Also
     * update poll params according to link speed.
     */
    bzero(&pollParms, sizeof(IONetworkPacketPollingParameters));
    
    if (spd == SPEED_10) {
        pollParms.lowThresholdPackets = 2;
        pollParms.highThresholdPackets = 8;
        pollParms.lowThresholdBytes = 0x400;
        pollParms.highThresholdBytes = 0x1800;
        pollParms.pollIntervalTime = 1000000;  /* 1ms */
    } else {
        pollParms.lowThresholdPackets = 10;
        pollParms.highThresholdPackets = 40;
        pollParms.lowThresholdBytes = 0x1000;
        pollParms.highThresholdBytes = 0x10000;
        
        if (spd == SPEED_5000)
            pollParms.pollIntervalTime = (mtu < 4076) ? pollTime5G : (pollTime5G + 10000);
        else if (spd == SPEED_2500)
            pollParms.pollIntervalTime = pollTime2G;
        else if (spd == SPEED_1000)
            pollParms.pollIntervalTime = 170000;   /* 170µs */
        else
            pollParms.pollIntervalTime = 1000000;  /* 1ms */
    }
    netif->setPacketPollingParameters(&pollParms, 0);
    DebugLog("pollIntervalTime: %lluµs\n", (pollParms.pollIntervalTime / 1000));

    netif->startOutputThread();

    IOLog("Link up on en%u, %s, %s, %s%s\n", netif->getUnitNumber(), speedName, duplexName, flowName, eeeName);
}

void LucyRTL8125::setLinkDown()
{
    struct rtl8125_private *tp = &linuxData;
    
    deadlockWarn = 0;

    /* Stop output thread and flush output queue. */
    netif->stopOutputThread();
    netif->flushOutputQueue();

    /* Update link status. */
    clear_mask((__LINK_UP_M | __POLL_MODE_M), &stateFlags);
    setLinkStatus(kIONetworkLinkValid);

    rtl812xLinkDownPatch(tp);
    clearRxTxRings();

    /* Enable link change interrupt. */
    intrMask = intrMaskRxTx;
    RTL_W32(tp, IMR0_8125, intrMask);

    rtl812xSetPhyMedium(tp, tp->autoneg, tp->speed, tp->duplex, tp->advertising);
    
    IOLog("Link down on en%u\n", netif->getUnitNumber());
}

void LucyRTL8125::timerActionRTL8125(IOTimerEventSource *timer)
{
    struct rtl8125_private *tp = &linuxData;
    UInt64 now;
    
    clock_get_uptime(&now);

#ifdef DEBUG_INTR
    UInt32 rxIntr = etherStats->dot3RxExtraEntry.interrupts - lastRxIntrupts;
    UInt32 txIntr = etherStats->dot3TxExtraEntry.interrupts - lastTxIntrupts;
    UInt32 tmrIntr = tmrInterrupts - lastTmrIntrupts;

    lastRxIntrupts = etherStats->dot3RxExtraEntry.interrupts;
    lastTxIntrupts = etherStats->dot3TxExtraEntry.interrupts;
    lastTmrIntrupts = tmrInterrupts;
    
    IOLog("rxIntr/s: %u, txIntr/s: %u, timerIntr/s: %u\n", rxIntr, txIntr, tmrIntr);
#endif
    
    if (!test_bit(__LINK_UP, &stateFlags))
        goto done;

    rtl812xDumpTallyCounter(tp);
    thread_call_enter_delayed(statCall, statDelay);

    /* Check for tx deadlock. */
    if (txHangCheck())
        goto done;
    
    timerSource->wakeAtTime(now +timerInterval);

done:
    txDescDoneLast = txDescDoneCount;
    
}

#pragma mark --- statistics update methods ---

void LucyRTL8125::rtl812xDumpTallyCounter(struct rtl8125_private *tp)
{
    UInt32 cmd;

    RTL_W32(tp, CounterAddrHigh, (statPhyAddr >> 32));
    cmd = statPhyAddr & 0x00000000ffffffff;
    RTL_W32(tp, CounterAddrLow, cmd);
    RTL_W32(tp, CounterAddrLow, cmd | CounterDump);
}

void LucyRTL8125::runStatUpdateThread(thread_call_param_t param0)
{
    ((LucyRTL8125 *) param0)->statUpdateThread();
}

void LucyRTL8125::statUpdateThread()
{
    struct rtl8125_private *tp = &linuxData;
    UInt32 sgColl, mlColl;

    if (!(RTL_R32(tp, CounterAddrLow) & CounterDump)) {
        netStats->inputPackets = OSSwapLittleToHostInt64(statData->rxPackets) & 0x00000000ffffffff;
        netStats->inputErrors = OSSwapLittleToHostInt32(statData->rxErrors);
        netStats->outputPackets = OSSwapLittleToHostInt64(statData->txPackets) & 0x00000000ffffffff;
        netStats->outputErrors = OSSwapLittleToHostInt32(statData->txErrors);
        
        sgColl = OSSwapLittleToHostInt32(statData->txOneCollision);
        mlColl = OSSwapLittleToHostInt32(statData->txMultiCollision);
        netStats->collisions = sgColl + mlColl;
        
        etherStats->dot3StatsEntry.singleCollisionFrames = sgColl;
        etherStats->dot3StatsEntry.multipleCollisionFrames = mlColl;
        etherStats->dot3StatsEntry.alignmentErrors = OSSwapLittleToHostInt16(statData->alignErrors);
        etherStats->dot3StatsEntry.missedFrames = OSSwapLittleToHostInt16(statData->rxMissed);
        etherStats->dot3TxExtraEntry.underruns = OSSwapLittleToHostInt16(statData->txUnderun);
        
        etherStats->dot3RxExtraEntry.frameTooShorts = OSSwapLittleToHostInt32(statData->rxRunt);
        etherStats->dot3RxExtraEntry.overruns = OSSwapLittleToHostInt32(statData->rxMacMissed);
        etherStats->dot3RxExtraEntry.resourceErrors = OSSwapLittleToHostInt32(statData->rxMacError);
    }
}

#pragma mark --- miscellaneous functions ---

static inline void prepareTSO4(mbuf_t m, UInt32 *tcpOffset, UInt32 *mss)
{
    struct ip *iphdr;
    struct tcphdr *tcphdr;
    UInt16 *addr;
    int i = (int)mbuf_len(m);
    UInt32 csum32 = 6;
    UInt32 il;

    /*
     * VLAN packets have the L3 and L4 headers in the second mbuf.
     * The first one carries only the L2 header.
     */
    if (i == ETH_HLEN)
        iphdr = (struct ip *)mbuf_data(mbuf_next(m));
    else
        iphdr = (struct ip *)((UInt8 *)mbuf_data(m) + ETH_HLEN);

    addr = (UInt16 *)&iphdr->ip_src;
    
    for (i = 0; i < 4; i++) {
        csum32 += ntohs(*addr++);
        csum32 += (csum32 >> 16);
        csum32 &= 0xffff;
    }
    il = ((iphdr->ip_hl & 0x0f) << 2);
    tcphdr = (struct tcphdr *)((UInt8 *)iphdr + il);
    //DebugLog("IPv4 header length: %u\n", il);
    
    /* Fill in the pseudo header checksum for TSOv4. */
    tcphdr->th_sum = htons((UInt16)csum32);

    *tcpOffset = ETH_HLEN + il;
    
    if (*mss > MSS_MAX)
        *mss = MSS_MAX;
}

static inline void prepareTSO6(mbuf_t m, UInt32 *tcpOffset, UInt32 *mss)
{
    struct ip6_hdr *ip6Hdr;
    struct tcphdr *tcpHdr;
    int i = (int)mbuf_len(m);
    UInt32 csum32 = 6;
    
    /*
     * VLAN packets have the L3 and L4 headers in the second mbuf.
     * The first one carries only the L2 header.
     */
    if (i == ETH_HLEN)
        ip6Hdr = (struct ip6_hdr *)mbuf_data(mbuf_next(m));
    else
        ip6Hdr = (struct ip6_hdr *)((UInt8 *)mbuf_data(m) + ETH_HLEN);

    ip6Hdr->ip6_ctlun.ip6_un1.ip6_un1_plen = 0;

    for (i = 0; i < 16; i++) {
        csum32 += ntohs(ip6Hdr->ip6_src.__u6_addr.__u6_addr16[i]);
        csum32 += (csum32 >> 16);
        csum32 &= 0xffff;
    }
    tcpHdr = (struct tcphdr *)((UInt8 *)ip6Hdr + kIPv6HdrLen);
    
    /* Fill in the pseudo header checksum for TSOv6. */
    tcpHdr->th_sum = htons((UInt16)csum32);

    *tcpOffset = ETH_HLEN + kIPv6HdrLen;
    
    if (*mss > MSS_MAX)
        *mss = MSS_MAX;
}

static unsigned const ethernet_polynomial = 0x04c11db7U;

static inline u32 ether_crc(int length, unsigned char *data)
{
    int crc = -1;
    
    while(--length >= 0) {
        unsigned char current_octet = *data++;
        int bit;
        for (bit = 0; bit < 8; bit++, current_octet >>= 1) {
            crc = (crc << 1) ^
            ((crc < 0) ^ (current_octet & 1) ? ethernet_polynomial : 0);
        }
    }
    return crc;
}
