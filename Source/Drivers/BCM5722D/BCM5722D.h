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

#ifndef BCM5722D_BCM5722D_H
#define BCM5722D_BCM5722D_H

#ifdef __cplusplus
extern "C" {
#endif // __cplusplus
    
#include <libkern/libkern.h>
#include <libkern/OSAtomic.h>
#include <libkern/OSByteOrder.h>
#include <machine/limits.h>
#include <net/ethernet.h>
#include <sys/socket.h>
#include <net/if.h>
#include <net/if_var.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <netinet/ip6.h>
#include <netinet/tcp.h>
#include <sys/appleapiopts.h>
#include <sys/errno.h>
#include <sys/kpi_mbuf.h>
    
#ifdef __cplusplus
}
#endif // __cplusplus

#ifdef __cplusplus

#include <IOKit/network/IOMbufMemoryCursor.h>
#include <IOKit/IOBufferMemoryDescriptor.h>
#include <IOKit/IOCommandGate.h>
#include <IOKit/IOFilterInterruptEventSource.h>
#include <IOKit/IOLib.h>
#include <IOKit/IOLocks.h>
#include <IOKit/IOTimerEventSource.h>
#include <IOKit/IOTypes.h>
#include <IOKit/network/IOEthernetController.h>
#include <IOKit/network/IOEthernetInterface.h>
#include <IOKit/network/IOBasicOutputQueue.h>
#include <IOKit/pci/IOPCIDevice.h>

#endif // __cplusplus

#include "Common.h"
#include "PHY.h"

#define BCM5722D my_name_adlan_BCM5722D

#define BUMP_NETSTAT(x) do { networkStats->x += 1; } while (0)
#define BUMP_ETHSTAT(x) do { ethernetStats->dot3StatsEntry.x += 1; } while (0)
#define BUMP_TXSTAT(x) do { ethernetStats->dot3TxExtraEntry.x += 1; } while (0)
#define BUMP_RXSTAT(x) do { ethernetStats->dot3RxExtraEntry.x += 1; } while (0)

enum
{
  kMaxPacketSize     = kIOEthernetMaxPacketSize +  4,
  kTxBDCount         = 512,
  kTxSlots           = kTxBDCount - 1,   // 5920G 2.5.9: send descriptors in use at most (tg3 TG3_DEF_TX_RING_PENDING).
                             // With all 512 used the producer index equals the consumer index, which means "empty" to the
                             // chip (and to checkSendRing): nothing is sent, nothing completes, the queue stays stalled.
                             // The receive ring got its empty slot in 2.5.7
  kRxBDCount         = 512,
  kTxMaxSegmentCount = 64,   // 5920G 2.5.1: was 384 (0.75 * ring): outputPacket keeps this many 16-byte
                             // segments on the kernel stack (6 KB of 16) deep inside tcp_output; 64 covers a
                             // 64 KB TSO frame in 2 KB clusters, anything longer is coalesced by the cursor
  kRxMaxSegmentCount = 1,
  kWatchDogTimeout   = 5000  // ms
};


enum BOption
{
  kOptionDefault = 0,
  kBDOptionReuse,      // [configureRxDescriptor] Reuse the buffer descriptor
};


class BCM5722D : public IOEthernetController
{
  OSDeclareDefaultStructors(BCM5722D);

 private:
  IOPCIDevice            *pciNub;
  IOMemoryMap            *csrMap;
  IOWorkLoop             *workLoop;
  volatile void          *csrBase;
  IOInterruptEventSource *interruptSource;
  IOEthernetInterface    *netIface;
  IOTimerEventSource     *timerSource;
  IOEthernetAddress       ethAddress;
  IOEthernetAddress       permAddress;     // 5920G 2.5.6: the address found at probe, handed to the next system
  IOOutputQueue          *transmitQueue;
  IONetworkStats         *networkStats;
  IOEthernetStats        *ethernetStats;
  OSDictionary           *mediumDict;

  IOBufferMemoryDescriptor  *txMD;
  BTxBufferDescriptor       *txBD;
  IOPhysicalAddress          txAddress;
  IOMbufNaturalMemoryCursor *txCursor;
  mbuf_t                     txPacketArray[kTxBDCount];

  IOBufferMemoryDescriptor  *rxMD;
  BRxBufferDescriptor       *rxBD;
  IOPhysicalAddress          rxAddress;
  IOMbufNaturalMemoryCursor *rxCursor;
  mbuf_t                     rxPacketArray[kRxBDCount];

  IOBufferMemoryDescriptor *rxReturnMD;
  BRxBufferDescriptor      *rxReturnBD;
  IOPhysicalAddress         rxReturnAddress;

  IOBufferMemoryDescriptor *statusBlockMD;
  BStatusBlock             *statusBlock;
  IOPhysicalAddress         statusBlockAddress;

  UInt16        asicRevision;
  UInt16        deviceID;
  UInt32        txQueueLength;
    bool          queueStalled;
  bool          tsoEnabled;       // 5920G 2.5.7: IPv4 TSO, set in prepareDriver(): ASICREV_A/B only, unless -bcm5722d-tso; -bcm5722d-notso wins
  bool          tsoNoTso;         // 5920G 2.5.7: boot-arg -bcm5722d-notso
  bool          tsoForce;         // 5920G 2.5.7: boot-arg -bcm5722d-tso
  UInt32        linkPollFixes;    // 5920G 2.5.5: link changes the 5 s timer found (no interrupt came)
  UInt32        linkPollMiss;     // 5920G 2.5.5: ticks in a row the PHY and the reported link disagreed
  UInt32        txCopiedPackets;  // 5920G 2.5.0: TX packets copied to dodge the 5787 short-DMA / 4 GB bugs
  UInt32        rxChecksumBad;    // 5920G 2.5.1: frames whose chip checksum was not 0xFFFF (left to the stack)
  UInt32        txQueueKicks;     // 5920G 2.5.1: stalled output queue restarted by the 5 s timer
  UInt32        txStuckTicks;     // 5920G 2.5.1: timer ticks with sends pending and no completion
  UInt32        txStuckEvents;    // 5920G 2.5.1: times the send ring looked hung (doorbell rung again)
  UInt16        txLastConsumer;   // 5920G 2.5.1: send consumer index at the previous timer tick
  // 5920G 2.5.9: chip reset when the doorbell did not help (recoverStuckTransmit, Private.cpp)
  UInt32        txResets;         // chip resets done for a stuck send ring
  UInt32        txResetsInRow;    // of those, since a send last completed (spaces the next one out)
  UInt32        holdLimit;        // 1 s ticks a link loss is held before it is reported: 3, or 8 after such a reset
  UInt32        multicastHash[4]; // last multicast filter the stack asked for (a chip reset clears the registers)
  bool          txResetOff;       // boot-arg -bcm5722d-noreset
  // 5920G 2.5.8: PHY bring-up / link handling (tg3 + FreeBSD brgphy/mii recipes, see PHY.cpp)
  UInt16        advFe;            // last value written to MII ADVERTISE (0 = none yet)
  UInt16        advGe;            // last value written to MII 1000BASE-T control
  UInt32        linkDownMs;       // how long (timer ms) the PHY has shown no link
  UInt32        anRetries;        // autonegotiation restarts done by the timer
  UInt32        miiTimeouts;      // MII reads / writes that never completed
  UInt32        linkPollTicks;    // timer ticks that read the PHY (proves the poll ran)
  UInt32        linkHeldFlaps;    // link losses shorter than the hold, never reported to the stack
  UInt32        linkLosses;       // link losses reported to the stack
  UInt32        holdTicks;        // 1 s ticks into the current link-down hold
  UInt32        timerPeriodMs;    // period the timer was last armed with
  UInt32        pwrMgmtThresh;    // tg3 pwrmgmt_thresh: PCIE_PWR_MGMT_THRESH L1 bits as the bootcode left them
  UInt32        sramCfg3;         // NIC SRAM DATA_CFG_3 (0xd3c) as read after reset (0xffffffff = no signature)
  bool          aspmWorkaround;   // tg3 ASPM_WORKAROUND (ICH8 slow L1 exit): L1 threshold maxed while link up
  bool          linkReportedUp;   // what the stack was last told
  bool          linkHoldPending;  // link lost, not yet reported (hold running)
  bool          linkHoldOff;      // boot-arg -bcm5722d-nohold
  bool          anRetryOff;       // boot-arg -bcm5722d-noanretry
  UInt32        advFixes;         // foreign-advertisement renegotiations since enable() (at most 2)
  bool          magicPacketSupported;
  bool          wakeOnLanEnabled;
  bool          adapterEnabled;
  bool          interruptEnabled;
  bool          promiscuousModeEnabled;
  unsigned long currentPowerState;

  UInt16 txProducerIdx;
  UInt16 txLocalConsumerIdx;
    SInt16 txFreeSlot;

  UInt16 rxProducerIdx;
  UInt16 rxReturnConsumerIdx;
  UInt16 rxSegmentLength[kRxBDCount];

  UInt32 rxMode;
  UInt32 txMode;
  UInt32 macMode;
  UInt32 pciMiscHostControl;

  bool        autoNegotiate;
  UInt8       currentMediumIndex;
  UInt32      phyID;
  UInt16      phyFlags;
  MediaStatus media;

 public:

#pragma mark -
#pragma mark IOService Methods

  virtual bool start(IOService *provider);
  virtual void stop(IOService *provider);
  virtual void free(void);

#pragma mark -
#pragma mark IONetworkController Methods

  virtual IOReturn        enable(IONetworkInterface *iface);
  virtual IOReturn        disable(IONetworkInterface *iface);
    virtual void            systemWillShutdown(IOOptionBits specifier);
  virtual bool            createWorkLoop();
  virtual IOWorkLoop     *getWorkLoop(void) const;
  virtual IOOutputQueue  *createOutputQueue();
  virtual bool            configureInterface(IONetworkInterface *iface);
  virtual IOReturn        getChecksumSupport(UInt32 *checksumMask,
                                             UInt32 checksumFamily,
                                             bool isOutput);
  virtual IOReturn        getPacketFilters(const OSSymbol *group,
                                           UInt32 *filters) const;
  virtual IOReturn        getMaxPacketSize(UInt32 *maxSize) const;
  virtual UInt32          getFeatures() const;
  virtual IOReturn        registerWithPolicyMaker(IOService *policyMaker);
  virtual IOReturn        setPowerState(unsigned long powerStateOrdinal,
                                        IOService *policyMaker);
  virtual UInt32          outputPacket(mbuf_t m,
                                       void *param);
  virtual IOReturn        selectMedium(const IONetworkMedium *medium);
  virtual const OSString *newModelString() const;
  virtual const OSString *newRevisionString() const;
  virtual const OSString *newVendorString() const;

#pragma mark -
#pragma mark IOEthernetController Methods

  virtual IOReturn getHardwareAddress(IOEthernetAddress *address);
  virtual IOReturn setHardwareAddress(const IOEthernetAddress *address);
  virtual IOReturn setWakeOnMagicPacket(bool active);
  virtual IOReturn setMulticastMode(bool active);
  virtual IOReturn setMulticastList(IOEthernetAddress *addrs,
                                    UInt32 count);
  virtual IOReturn setPromiscuousMode(bool active);
#ifndef BCM_SL
  /* 5920G 2.5.6: getDebuggerLinkStatus() / setDebuggerMode() (IONetworkingFamily 2.x, reserved slots 0 / 1) are
     neither overridden nor called by this driver; the 10.6 build (-DBCM_SL, ionet-sl-shim headers) must keep it so,
     because IONetworkingFamily 1.10 does not export them. Any override of them goes here, never outside this #ifndef. */
#endif

#pragma mark -
#pragma mark MAC
#pragma mark -

#pragma mark -
#pragma mark Initialization/Reset

  bool     setupDriver(IOService *provider);
  bool     resetAdapter();
  void     initializePCIConfig();
  void     prepareDriver();
  bool     initializeAdapter();
  void     stopAdapter();
  IOReturn lockNVRAM();
  bool     readNVRAMWord(UInt32 offset, UInt32 *value);
  void     configureMACAddress();
  void     clearStatistics();
  void     updateStatistics();


#pragma mark -
#pragma mark Memory/Ring

  bool allocateDescriptorMemory(IOBufferMemoryDescriptor **memory,
                                IOByteCount size);
  void freeDescriptorMemory(IOBufferMemoryDescriptor **memory);
  bool allocateDriverMemory();
  bool configureRxDescriptor(UInt16 index, BOption options = kOptionDefault);
  bool initTxRing();
  void freeTxRing();
  bool initRxRing();
  void freeRxRing();


#pragma mark -
#pragma mark Interrupt Handling

  void enableInterrupts(bool active);
  void interruptOccurred(IOInterruptEventSource *source, int count);
  void timeoutOccurred(IOTimerEventSource *source);
  // 5920G 2.5.6: plain function event-source actions (no OSMemberFunctionCast, whose legacy-ABI decoder panics on i386 10.6)
  static void interruptAction(OSObject *owner, IOInterruptEventSource *source, int count);
  static void timeoutAction(OSObject *owner, IOTimerEventSource *source);
  void serviceTxInterrupt(UInt16 consumerIdx);
  void checkSendRing();             // 5920G 2.5.9
  bool recoverStuckTransmit();      // 5920G 2.5.9
  void serviceRxInterrupt(UInt16 producerIdx);


#pragma mark -
#pragma mark Reader/Writer

  void     writeCSR(UInt32 offset, UInt32 value);
  UInt32   readCSR(UInt32 offset);
  void     writeMemoryIndirect(UInt32 offset, UInt32 value);
  UInt32   readMemoryIndirect(UInt32 offset);
  void     writeMailbox(UInt32 offset, UInt32 value);
  UInt32   readMailbox(UInt32 offset);
  void     clearBit(UInt32 offset, UInt32 bit);
  void     setBit(UInt32 offset, UInt32 bit);


#pragma mark -
#pragma mark Helper

  UInt32 computeEthernetCRC(const UInt8 *address, int length);
  static bool isValidMACAddress(const UInt8 *mac);
  static bool macFromWords(UInt32 hi, UInt32 lo, UInt8 *mac);
  void   storeMACAddressForNextOS();
  void   prepareForWakeOnLanMode();


#pragma mark -
#pragma mark PHY
#pragma mark -

#pragma mark -
#pragma mark Initialization/Reset/Fixes

  bool     probePHY();
  bool     setupPHY();
  IOReturn resetPHY();
  void     acknowledgeInterrupt();
  void     configureMAC();
  void     enableLoopback();
  void     fixJitterBug();
  void     fixAdjustTrim();
  void     disableAutoPowerDown();
  void     restartAutoNegotiation();
  bool     advertisementMatches();
  void     snapshotPHY(const char *why);
  void     applyASPMWorkaround(bool linkUp);


#pragma mark -
#pragma mark Medium

  void     addNetworkMedium(UInt32 type,
                            UInt32 speed,
                            UInt32 index);
  void     probeMediaCapability();
  IOReturn setMedium(const IONetworkMedium *medium);


#pragma mark -
#pragma mark Link

  UInt16   resolvePauseAdvertisement(FlowControl flowControl);
  void     setupFlowControl(UInt16 local, UInt16 partner);
  void     configureLinkAdvertisement(LinkSpeed linkSpeed,
                                      LinkDuplex linkDuplex);
  bool     startAutoNegotiation(LinkSpeed changeSpeed,
                                LinkDuplex changeDuplex);
  bool     forceLinkSpeedDuplex(LinkSpeed changeSpeed,
                                LinkDuplex changeDuplex);
  void     resolveOperatingSpeedAndLinkDuplex(UInt16 status);
  void     enableAutoMDIX(bool active);
  void     enableEthernetAtWirespeed();
  void     reportLinkStatus();


#pragma mark -
#pragma mark Interrupt Handling

  void serviceLinkInterrupt();


#pragma mark -
#pragma mark Reader/Writer

  IOReturn writeMII(UInt8 reg, UInt16 value);
  IOReturn readMII(UInt8 reg, UInt16 *value);

};

#endif
