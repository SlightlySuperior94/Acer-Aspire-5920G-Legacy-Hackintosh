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

#define TX_RING_SIZE      (kTxBDCount * (sizeof(BTxBufferDescriptor)))
#define RX_RING_SIZE      (kRxBDCount * (sizeof(BRxBufferDescriptor)))
#define STATUS_BLOCK_SIZE (sizeof(BStatusBlock))

#pragma mark -
#pragma mark Initialization


bool BCM5722D::resetAdapter()
{
  UInt32 reset;
  UInt32 value;
  UInt16 pciCommand;

  enableInterrupts(false);

  lockNVRAM();

  writeCSR(MAR_MODE, MAR_MODE_ENABLE);

  pciNub->extendedConfigWrite32(BPCI_MISCHOSTCTL, pciMiscHostControl);

  pciCommand = pciNub->extendedConfigRead16(kIOPCIConfigCommand);

  if (GET_ASICREV(asicRevision) != ASICREV_C) {
    writeCSR(GCR_FASTBOOT, 0);
  }

  writeMemoryIndirect(SRAM_SOFT_GENCOMM, T3_MAGIC_NUMBER);

  reset = (GCR_MISCCFG_CORECLOCKRST |
           GCR_MISCCFG_GPHYPWRDWN |
           GCR_MISCCFG_TP_66MHZ
           );

  // #tg3 - Force PCIe 1.0a
  if (readCSR(PCIE_TSTCTL) == (PCIE_TSTCTL_10MODE |
                               PCIE_TSTCTL_SCRAMBLER)) {
    writeCSR(PCIE_TSTCTL, PCIE_TSTCTL_SCRAMBLER);
  }

  /* Causes machine lock when this bit is not set before chip reset */
  writeCSR(GCR_MISCCFG, GCR_MISCCFG_DISABLEGRCRST);
  reset |= GCR_MISCCFG_DISABLEGRCRST;

  if (GET_ASICREV(asicRevision) == ASICREV_C) {

    setBit(VCPU_STATUS, VCPU_STATUS_DRIVERRST);
    clearBit(WOL_MISCCSCTL, WOL_MISCCSCTL_VCPUHALT);

  }

  writeCSR(GCR_MISCCFG, reset);

  // Wait 100ms for PCIe systems
  IOSleep(100);

  enableInterrupts(false);

  pciNub->extendedConfigWrite16(kIOPCIConfigCommand, pciCommand);

  UInt16 pcieDevCtl;

  pcieDevCtl = pciNub->extendedConfigRead16(PCIECAP_DEVCTL);
  pcieDevCtl &= ~(PCIECAP_DEVCTL_RELAXORD |     // Disable relaxed ordering
                  PCIECAP_DEVCTL_NOSNOOP |      // Disable no snoop
                  PCIECAP_DEVCTL_MAXPLOAD_MASK  // Max payload: 128
                  );

  pciNub->extendedConfigWrite16(PCIECAP_DEVCTL, pcieDevCtl);

  pciNub->extendedConfigWrite16(PCIECAP_DEVSTAT, (PCIECAP_DEVSTAT_CED |
                                          PCIECAP_DEVSTAT_NFED |
                                          PCIECAP_DEVSTAT_FED |
                                          PCIECAP_DEVSTAT_URD
                                          ));

  writeCSR(MAR_MODE, MAR_MODE_ENABLE);

  pciNub->extendedConfigWrite32(BPCI_MISCHOSTCTL, pciMiscHostControl);

  writeCSR(BPCI_STATE, (BPCI_STATE_EEPROM |
                        BPCI_STATE_EEPROMRETRY
                        ));

  writeCSR(GCR_MODECTL, (GCR_MODECTL_WSWAPNONFRAME |
                         GCR_MODECTL_BSWAP |
                         GCR_MODECTL_WSWAP
                         ));

  writeCSR(EMAC_MODE, 0);
  IODelay(40);

  // Step 16
  // #tg3
  int i;

  if (GET_ASICREV(asicRevision) == ASICREV_C) {

    for (i = 0; i < 200; i++) {

      if (readCSR(VCPU_STATUS) & VCPU_STATUS_INITDONE) {
        break;
      }

      IODelay(100);

    }
  } else {

    for (i = 0; i < 100000; i++) {

      value = readMemoryIndirect(SRAM_SOFT_GENCOMM);

      if (value == ~T3_MAGIC_NUMBER) {
        break;
      }

      IODelay(10);

    }
  }

  DebugLog("%X to %X in %d iterations",
           T3_MAGIC_NUMBER, ~T3_MAGIC_NUMBER, i);

  writeCSR(PCIE_TLPCTL, (PCIE_TLPCTL_DATAFIFOPROTECT |
                         PCIE_TLPCTL_IRQMODEFIX
                         ));

  // 5920G 2.5.8: tg3_chip_reset -> tg3_mdio_start: MI mode = MAC_MI_MODE_BASE (0x000c0000), auto-poll off, after
  // every core reset, so the MDIO clock never depends on what the bootcode or the previous system left there
  // 2.5.8 review: only on the chips without a CPMU (5755/M, 5754/M, 5787/M). tg3 uses MAC_MI_MODE_500KHZ_CONST on
  // CPMU chips (5784, 5761, 5778x), whose core clock can slow down, so those keep what they had before 2.5.8
  {
    UInt16 rev = GET_ASICREV(asicRevision);
    if (rev == ASICREV_A || rev == ASICREV_B) {
      writeCSR(EMAC_MIMODE, EMAC_MIMODE_CLOCK_66MHZ);
      IODelay(80);
    }
  }

  return true;
} // reset()


bool BCM5722D::initializeAdapter()
{
  UInt32 value;
  int i;

  writeCSR(BPCI_MEMWINBASEADDR, 0);

  // #tg3
  // 0x40180000 ?
  writeCSR(BPCI_DMARWCTL, 0x76180000);

  // Step 22
  writeCSR(GCR_MODECTL, (GCR_MODECTL_WSWAPNONFRAME |
                         GCR_MODECTL_BSWAP |
                         GCR_MODECTL_WSWAP |
                         GCR_MODECTL_HOSTSENDBD |
                         GCR_MODECTL_HOSTSTACKUP |
                         GCR_MODECTL_NOTXPHDRCSUM |
                         GCR_MODECTL_IRQONMACATTN
                         ));

  // The core clock of the device runs at 66MHz
  value = readCSR(GCR_MISCCFG);
  value |= GCR_MISCCFG_TP_66MHZ;
  writeCSR(GCR_MISCCFG, value);

  // Step 28

  writeCSR(BMC_RDMAMBUFLOWAT, 0);

  // #tg3
  if (GET_ASICREV(asicRevision) == ASICREV_C) {

    writeCSR(BMC_RXMBUFLOWAT, 0x4);
    writeCSR(BMC_MBUFHIWAT, 0x10);

  } else {

    writeCSR(BMC_RXMBUFLOWAT, 0x10);
    writeCSR(BMC_MBUFHIWAT, 0x60);

  }

  writeCSR(EMAC_LOWATMAXRXFRAMES, 2);

  writeCSR(BMC_DMADESCRLOWAT, 5);
  writeCSR(BMC_DMADESCRHIWAT, 10);

  writeCSR(BMC_MODE, (BMC_MODE_ENABLE | BMC_MODE_ATTN));

  for (i = 0; i < 1000; i++) {

    if ((readCSR(BMC_MODE) & BMC_MODE_ENABLE)) {
      break;
    }

    IODelay(10);

  }

  if (i == 1000) {

    Log("Unable to start device buffer manager");
    return false;

  }

  writeCSR(FTQ_RESET, 0xFFFFFFFF);
  writeCSR(FTQ_RESET, 0x0);

  // Step 33
  writeCSR(RXDBDI_RXPRCB_HOSTADDR_HI, HOSTADDRESS_HI(rxAddress));
  writeCSR(RXDBDI_RXPRCB_HOSTADDR_LO, HOSTADDRESS_LO(rxAddress));
  writeCSR(RXDBDI_RXPRCB_MAXLEN, (0x200 << RCB_MAXLEN_SHIFT)); // 512
  writeCSR(RXDBDI_RXPRCB_NICADDR, SRAM_RXP_RING);

  value = 25;

  // #tg3
  if (GET_ASICREV(asicRevision) == ASICREV_C) {

    switch (GET_REVID(asicRevision)) {

      case REVLEVEL_A0:
      case REVLEVEL_A1:
      case REVLEVEL_A2:
        writeCSR(TXDI_TXISOPKT, (readCSR(TXDI_TXISOPKT) & ~0x3) | 0x2);
        break;

      default:
      {
        DebugLog("ATTENTION: unknown GET_REVID(asicRevision): %x", GET_REVID(asicRevision));
        break;
      }

    }

    // #tg3 - Calculated from TG3_RX_INTERNAL_RING_SZ_5906 / 2
    value = 16;

  }

  writeCSR(RXBDI_RXBDPRINGTHOLD, value);

  writeMailbox(HPMBX_TXPIDX_LO, 0);

  UInt32 address;

  address = MEMWIN_START + SRAM_TX_RING_RCB;
  writeCSR(address + RCB_HOSTADDR_HI, HOSTADDRESS_HI(txAddress));
  writeCSR(address + RCB_HOSTADDR_LO, HOSTADDRESS_LO(txAddress));
  writeCSR(address + RCB_MAXLEN_FLAGS, (kTxBDCount << RCB_MAXLEN_SHIFT));
  writeCSR(address + RCB_NICADDR, SRAM_TX_RING);

  // Step 37
  // BCM5755/M supports up to 4 receive return ring. Disable the other 3
  if (GET_ASICREV(asicRevision) == ASICREV_A) {

    value = SRAM_RXR_RING_RCB + SRAM_RXR_RING_RCB_NEXT * 4;

    for (address = SRAM_RXR_RING_RCB + SRAM_RXR_RING_RCB_NEXT;
         address < value;
         address += SRAM_RXR_RING_RCB_NEXT) {
      writeMemoryIndirect(address + RCB_MAXLEN_FLAGS,
                          RCB_FLAGS_RING_DISABLED);
    }
  }

  // Step 38
  address = MEMWIN_START + SRAM_RXR_RING_RCB;
  writeCSR(address + RCB_HOSTADDR_HI, HOSTADDRESS_HI(rxReturnAddress));
  writeCSR(address + RCB_HOSTADDR_LO, HOSTADDRESS_LO(rxReturnAddress));
  writeCSR(address + RCB_MAXLEN_FLAGS, (0x200 << RCB_MAXLEN_SHIFT));
  writeCSR(address + RCB_NICADDR, 0);

  writeMailbox(HPMBX_RXPIDX_LO, 0);

  // Step 42
  // Max MTU = kIOEthernetMaxPacketSize(1518) + Vlan Tag(4)
  writeCSR(EMAC_RXMTUSIZE, kIOEthernetMaxPacketSize + 4);

  // Configure transmit inter-packet gap
  writeCSR(EMAC_TXLEN, 0x2620);

  writeCSR(EMAC_RXRULESCONF, EMAC_RXRULESCONF_DEF01);

  // Step 45
  writeCSR(RXLP_CONF, 0x181);

  // Step 46
  // TODO: Verify DACK issue
  value = readCSR(RXLP_STATSENABLE);
  value &= ~RXLP_STATSENABLE_DACKFIX;
  writeCSR(RXLP_STATSENABLE, value);
  //writeCSR(RXLP_STATSENABLE, 0xFFFFFF);

  // Step 47
  writeCSR(RXLP_STATSCTL, RXLP_STATSCTL_ENABLE);

  writeCSR(TXDI_STATSENABLE, 0xFFFFFF);

  writeCSR(TXDI_STATSCTL, (TXDI_STATSCTL_ENABLE |
                           TXDI_STATSCTL_FASTUPDATE
                           ));

  // Step 50
  writeCSR(HCC_MODE, 0);

  for (i = 0; i < 2000; i++) {

    if (!(readCSR(HCC_MODE) & HCC_MODE_ENABLE)) {
      break;
    }

    IODelay(10);

  }

  // 5920G 2.4.0: Linux tg3's defaults for the 5705-and-later chips (tg3_init_coal: rx 50 us / 5 frames,
  // tx 150 us / 53 frames, 1 / 5 frames during the interrupt). Was rx 150 us / 10 frames: a received packet
  // could wait 150 us for its interrupt, which slows ping, ssh and small-window TCP. Fewer tx-done interrupts too.
  writeCSR(HCC_RXCOALTICKS, 50);
  writeCSR(HCC_TXCOALTICKS, 150);

  // Step 53
  writeCSR(HCC_RXMAXCOALBDCNT, 5);
  writeCSR(HCC_TXMAXCOALBDCNT, 53);

  writeCSR(HCC_RXMAXCOALBDCNTIRQ, 1);
  writeCSR(HCC_TXMAXCOALBDCNTIRQ, 5);

  writeCSR(HCC_STATUSBLOCKHOSTADDR_HI, HOSTADDRESS_HI(statusBlockAddress));
  writeCSR(HCC_STATUSBLOCKHOSTADDR_LO, HOSTADDRESS_LO(statusBlockAddress));

  // Step 56
  writeCSR(HCC_MODE, (HCC_MODE_STATBLKSIZE_32 |
                      HCC_MODE_ENABLE
                      ));

  writeCSR(RXBDC_MODE, (RXBDC_MODE_ENABLE |
                        RXBDC_MODE_ATTN
                        ));

  writeCSR(RXLP_MODE, RXLP_MODE_ENABLE);

  writeCSR(EMAC_MODE, (macMode |
                       EMAC_MODE_RXSTATSCLR |
                       EMAC_MODE_TXSTATSCLR |
                       EMAC_MODE_PORTMODE_MII
                       ));
  IODelay(40);

  writeCSR(GCR_MISCLCLCTL, (GCR_MISCLCLCTL_IRQONATTN |
                            GCR_MISCLCLCTL_AUTOSEEPROMACC
                            ));
  IODelay(100);

  // Step 63
  value = (WDMA_MODE_ENABLE |
           WDMA_MODE_TGTABORTATTN |
           WDMA_MODE_MSTABORTATTN |
           WDMA_MODE_PARABORTATTN |
           WDMA_MODE_HOSTADDROFLOWATTN |
           WDMA_MODE_FIFOORUNATTN |
           WDMA_MODE_FIFOURUNATTN |
           WDMA_MODE_FIFOOWRITEATTN |
           WDMA_MODE_WLONGERLENATTN |
           WDMA_MODE_STATTAGFIX
           );

  writeCSR(WDMA_MODE, value);
  IODelay(40);

  value = (RDMA_MODE_ENABLE |
           RDMA_MODE_TGTABORTATTN |
           RDMA_MODE_MSTABORTATTN |
           RDMA_MODE_PARABORTATTN |
           RDMA_MODE_HOSTADDROFLOWATTN |
           RDMA_MODE_FIFOORUNATTN |
           RDMA_MODE_FIFOURUNATTN |
           RDMA_MODE_FIFOOREADATTN |
           RDMA_MODE_WLONGERLENATTN |
           RDMA_MODE_BURSTLEN_LONG
           );

  // 5920G 2.5.0: bit 27 = IPv4 LSO enable (tg3 RDMAC_MODE_IPV4_LSO_EN, HW_TSO_2)
  if (tsoEnabled) {
    value |= BIT(27);
  }

  writeCSR(RDMA_MODE, value);
  IODelay(40);

  writeCSR(RXDC_MODE, (RXDC_MODE_ENABLE |
                       RXDC_MODE_ATTN
                       ));

  writeCSR(TXDC_MODE, TXDC_MODE_ENABLE);

  writeCSR(TXBDC_MODE, (TXBDC_MODE_ENABLE |
                        TXBDC_MODE_ATTN
                        ));

  writeCSR(RXBDI_MODE, (RXBDI_MODE_ENABLE |
                        RXBDI_MODE_ATTN
                        ));

  writeCSR(RXDBDI_MODE, (RXDBDI_MODE_ENABLE |
                         RXDBDI_MODE_ILLEGALRTNRINGSZ
                         ));

  // 5920G 2.5.0: tg3 writes SNDDATAI_MODE_ENABLE | 0x8 on every HW TSO chip
  writeCSR(TXDI_MODE, tsoEnabled ? (TXDI_MODE_ENABLE | 0x8) : TXDI_MODE_ENABLE);

  writeCSR(TXBDI_MODE, (TXBDI_MODE_ENABLE |
                        TXBDI_MODE_ATTN
                        ));

  writeCSR(TXBDS_MODE, (TXBDS_MODE_ENABLE |
                        TXBDS_MODE_ATTN
                        ));

  writeCSR(EMAC_TXMODE, txMode);
  IODelay(40);

  writeCSR(EMAC_RXMODE, rxMode);
  IODelay(40);

  if (readCSR(EMAC_MIMODE) & EMAC_MIMODE_PORTPOLL) {
    writeCSR(EMAC_MIMODE, EMAC_MIMODE_CLOCK_66MHZ);
  }

  // Leave LED mode as-is.
  //writeCSR(EMAC_LEDCTL, EMAC_LEDCTL_MODE_PHY1);

  writeCSR(EMAC_MISTAT, EMAC_MISTAT_LINKSTAT);

  writeCSR(EMAC_EVENT, EMAC_EVENT_LNKSTATECHGD);

  return true;
} // initializeAdapter()


void BCM5722D::prepareDriver()
{
  // Set default value
  txQueueLength = 1000;

  UInt32 value;

  value = readCSR(BPCI_MISCHOSTCTL);
  asicRevision = (value >> BPCI_MISCHOSTCTL_ASICREV_SHFT);

	deviceID = pciNub->extendedConfigRead16(kIOPCIConfigDeviceID);

  /* 5920G 2.5.7: hardware TSO only on the HW_TSO_2 family proven on the 5920G (ASICREV_A 5755/M, ASICREV_B
     5754/M, 5787/M); off on 5906 (10/100), 5752 (HW_TSO_1), 5784, 5761, 5722 and 5778x unless -bcm5722d-tso.
     -bcm5722d-notso always wins. */
  {
    UInt16 rev = GET_ASICREV(asicRevision);
    const char *chip = "unknown chip";
    for (int i = 0; devices[i].id; i++) {
      if (devices[i].id == deviceID) { chip = devices[i].model; break; }
    }
    tsoEnabled = !tsoNoTso && (tsoForce || rev == ASICREV_A || rev == ASICREV_B);
#ifdef BCM_SL
    IOLog("BCM5722D-5920G 2.5.9 (10.6): %s (asic 0x%x), TSO %s\n", chip, rev,
#else
    IOLog("BCM5722D-5920G 2.5.9: %s (asic 0x%x), TSO %s\n", chip, rev,
#endif
          tsoEnabled ? (tsoForce && rev != ASICREV_A && rev != ASICREV_B ? "on (-bcm5722d-tso)" : "on")
                     : (tsoNoTso ? "off (-bcm5722d-notso)" : "off (not proven on this chip)"));
  }

  // Set default register value
  macMode = (EMAC_MODE_TDE |
             EMAC_MODE_RDE |
             EMAC_MODE_FHDE |
             EMAC_MODE_RXSTATSENA |
             EMAC_MODE_TXSTATSENA
             );

  pciMiscHostControl =  (BPCI_MISCHOSTCTL_MASKIRQOUT |
                         BPCI_MISCHOSTCTL_WORDSWAP |
                         BPCI_MISCHOSTCTL_STATERW |
                         BPCI_MISCHOSTCTL_INDACC |
                         BPCI_MISCHOSTCTL_TAGSTATMODE
                         );

  txMode = (EMAC_TXMODE_ENABLE |
            EMAC_TXMODE_LOCKUPFIX
            );

  rxMode = (EMAC_RXMODE_ENABLE |
            EMAC_RXMODE_IPV6PARSING
            );

  /* 5920G 2.5.6: tg3 reads the SRAM mailbox at probe, before any reset. The core reset below re-runs the boot code,
     which may rewrite or clear what the previous system left there, so keep the pre-reset words as a fallback. */
  pciNub->extendedConfigWrite32(BPCI_MISCHOSTCTL, pciMiscHostControl);
  UInt32 preResetHi = readMemoryIndirect(SRAM_MAC_ADDR_HI_MBOX);
  UInt32 preResetLo = readMemoryIndirect(SRAM_MAC_ADDR_LO_MBOX);

  resetAdapter();

  /* 5920G 2.5.8: tg3_get_eeprom_hw_cfg: with the "KevT" signature at NIC_SRAM_DATA_SIG, NIC_SRAM_DATA_CFG_3 bit
     NIC_SRAM_ASPM_DEBOUNCE turns on ASPM_WORKAROUND (PCIe, not 5785 / 57765+), and tg3_get_invariants keeps the
     bootcode's L1 threshold as pwrmgmt_thresh. -bcm5722d-aspmfix forces it on. */
  {
    UInt32 arg = 0;
    UInt32 sig = readMemoryIndirect(SRAM_DATA_SIG);
    sramCfg3 = (sig == T3_MAGIC_NUMBER) ? readMemoryIndirect(SRAM_DATA_CFG_3) : 0xFFFFFFFF;
    aspmWorkaround = (GET_ASICREV(asicRevision) != ASICREV_C) &&
                     ((sig == T3_MAGIC_NUMBER && (sramCfg3 & SRAM_DATA_CFG_3_ASPM_DEBOUNCE)) ||
                      PE_parse_boot_argn("-bcm5722d-aspmfix", &arg, sizeof(arg)));
    pwrMgmtThresh = readCSR(PCIE_PWRMGMT_THRESH) & PCIE_PWRMGMT_L1_THRESH_MASK;
    IOLog("BCM5722D-5920G 2.5.9: NVRAM cfg3 %08x, ASPM L1 workaround %s (L1 threshold %04x)\n",
          (unsigned)sramCfg3, aspmWorkaround ? "on" : "off", (unsigned)(pwrMgmtThresh >> 8));
    setProperty("ASPM L1 workaround (tg3 ICH8)", aspmWorkaround);
  }

  /* Only fetch address from MAC address registers. 5920G 2.5.4: the boot code fills them after the reset; when they
     still read 0, give it up to 0.5 s more */
  for (int tries = 0; tries < 5 && !readCSR(EMAC_MACADDR0_HI) && !readCSR(EMAC_MACADDR0_LO); tries++)
    IOSleep(100);
  value = readCSR(EMAC_MACADDR0_HI);
  ethAddress.bytes[0] = (value >> 8) & 0xFF;
  ethAddress.bytes[1] = value & 0xFF;

  value = readCSR(EMAC_MACADDR0_LO);
  ethAddress.bytes[2] = (value >> 24) & 0xFF;
  ethAddress.bytes[3] = (value >> 16) & 0xFF;
  ethAddress.bytes[4] = (value >> 8) & 0xFF;
  ethAddress.bytes[5] = value & 0xFF;

  /* 5920G 2.5.6 (10.6.8, 3 Dec and 28 Nov: 00:00:00:00:00:00 after a warm restart out of Leopard): when the
     registers hold no usable address, try in turn the NIC SRAM mailbox the boot code fills (tg3), the same mailbox
     as it was before the reset, NVRAM at 0x7C (tg3's next source), then the provider's "local-mac-address", and put
     a recovered address into the registers so the chip filters on it */
  const char *macSource = "registers";

  if (!isValidMACAddress(ethAddress.bytes)) {

    UInt8  mac[kIOEthernetAddressSize] = { 0, 0, 0, 0, 0, 0 };
    UInt32 hi = readMemoryIndirect(SRAM_MAC_ADDR_HI_MBOX);
    UInt32 lo = readMemoryIndirect(SRAM_MAC_ADDR_LO_MBOX);
    UInt32 nvHi, nvLo;
    OSData *data;

    macSource = "registers (no valid address in registers, SRAM mailbox, NVRAM or local-mac-address)";

    if ((hi >> 16) == SRAM_MAC_ADDR_SIG && macFromWords(hi, lo, mac)) {

      macSource = "SRAM mailbox";

    } else if ((preResetHi >> 16) == SRAM_MAC_ADDR_SIG && macFromWords(preResetHi, preResetLo, mac)) {

      macSource = "SRAM mailbox (before reset)";

    } else if (readNVRAMWord(NVM_MAC_ADDR_OFFSET, &nvHi) && readNVRAMWord(NVM_MAC_ADDR_OFFSET + 4, &nvLo) &&
               macFromWords(nvHi, nvLo, mac)) {

      macSource = "NVRAM";

    } else if ((data = OSDynamicCast(OSData, pciNub->getProperty("local-mac-address"))) &&
               data->getLength() == kIOEthernetAddressSize &&
               isValidMACAddress((const UInt8 *)data->getBytesNoCopy())) {

      memcpy(mac, data->getBytesNoCopy(), kIOEthernetAddressSize);
      macSource = "local-mac-address";

    }

    if (isValidMACAddress(mac)) {
      memcpy(ethAddress.bytes, mac, kIOEthernetAddressSize);
      configureMACAddress();
    }
  }

  // the card's own address, kept apart from ethAddress (which setHardwareAddress may change) for the hand-over
  if (isValidMACAddress(ethAddress.bytes)) {
    permAddress = ethAddress;
  }

  IOLog("BCM5722D: MAC from %s\n", macSource);
} // prepareAdapter()


/* 5920G 2.5.6: mailbox / NVRAM word layout (tg3): mac[0..1] = low half of hi, mac[2..5] = lo, big-endian bytes.
   Fills mac in all cases; true when the result is a usable address. */
bool BCM5722D::macFromWords(UInt32 hi, UInt32 lo, UInt8 *mac)
{
  mac[0] = (UInt8)(hi >> 8);
  mac[1] = (UInt8)hi;
  mac[2] = (UInt8)(lo >> 24);
  mac[3] = (UInt8)(lo >> 16);
  mac[4] = (UInt8)(lo >> 8);
  mac[5] = (UInt8)lo;

  return isValidMACAddress(mac);
} // macFromWords()


/* 5920G 2.5.6: one 32-bit NVRAM read through the command interface, as tg3_nvram_read (offsets below one flash page
   need no address translation); the value is as tg3_nvram_read returns it. Takes and releases the NVRAM
   arbitration; false on arbitration or command timeout. */
bool BCM5722D::readNVRAMWord(UInt32 offset, UInt32 *value)
{
  if (lockNVRAM() != kIOReturnSuccess) {
    return false;
  }

  UInt32 access = readCSR(NVM_ACCESS);
  writeCSR(NVM_ACCESS, access | NVM_ACCESS_ENABLE);

  writeCSR(NVM_ADDR, offset & NVM_ADDR_MASK);
  writeCSR(NVM_CMD, NVM_CMD_GO | NVM_CMD_FIRST | NVM_CMD_LAST | NVM_CMD_DONE);

  bool done = false;

  for (int i = 0; i < 10000; i++) {
    IODelay(10);
    if (readCSR(NVM_CMD) & NVM_CMD_DONE) {
      IODelay(10);
      done = true;
      break;
    }
  }

  if (done) {
    *value = readCSR(NVM_RDDATA);
  }

  writeCSR(NVM_ACCESS, access & ~NVM_ACCESS_ENABLE);
  writeCSR(NVM_SOFTARB, NVM_SOFTARB_REQ_CLR1);

  return done;
} // readNVRAMWord()


/* 5920G 2.5.6: an address the chip can filter on (not all 0, not all ff, not multicast) */
bool BCM5722D::isValidMACAddress(const UInt8 *mac)
{
  UInt8 orBytes = 0;
  UInt8 andBytes = 0xFF;

  for (int i = 0; i < kIOEthernetAddressSize; i++) {
    orBytes |= mac[i];
    andBytes &= mac[i];
  }

  return orBytes != 0 && andBytes != 0xFF && !(mac[0] & 0x01);
} // isValidMACAddress()


/* 5920G 2.5.6: after the disable reset, leave the card's own address (permAddress, found at probe; never one set
   with setHardwareAddress) in its address registers and in the NIC SRAM mailbox with the "HK" signature, where the
   next system's driver (Leopard, 10.6 2.3.6, these builds, tg3) finds it after a warm restart. An invalid address
   is never written. enable() programs ethAddress again. */
void BCM5722D::storeMACAddressForNextOS()
{
  const UInt8 *mac = permAddress.bytes;

  if (!isValidMACAddress(mac)) {
    return;
  }

  writeCSR(EMAC_MACADDR0_HI, (mac[0] << 8) | mac[1]);
  writeCSR(EMAC_MACADDR0_LO, ((UInt32)mac[2] << 24) | (mac[3] << 16) | (mac[4] << 8) | mac[5]);

  writeMemoryIndirect(SRAM_MAC_ADDR_HI_MBOX, (SRAM_MAC_ADDR_SIG << 16) | (mac[0] << 8) | mac[1]);
  writeMemoryIndirect(SRAM_MAC_ADDR_LO_MBOX, ((UInt32)mac[2] << 24) | (mac[3] << 16) | (mac[4] << 8) | mac[5]);
} // storeMACAddressForNextOS()


void BCM5722D::stopAdapter()
{
  static const struct StopSequence
  {
    UInt32 reg;
    UInt32 bit;
  } steps[] = {

    // Receive path shutdown
    {EMAC_RXMODE, EMAC_RXMODE_ENABLE},
    {RXBDI_MODE, RXBDI_MODE_ENABLE},
    {RXLP_MODE, RXLP_MODE_ENABLE},
    {RXDBDI_MODE, RXDBDI_MODE_ENABLE},
    {RXDC_MODE, RXDC_MODE_ENABLE},
    {RXBDC_MODE, RXBDC_MODE_ENABLE},

    // Transmit path shutdown
    {TXBDS_MODE, TXBDS_MODE_ENABLE},
    {TXBDI_MODE, TXBDI_MODE_ENABLE},
    {TXDI_MODE, TXDI_MODE_ENABLE},
    {RDMA_MODE, RDMA_MODE_ENABLE},
    {TXDC_MODE, TXDC_MODE_ENABLE},
    {TXBDC_MODE, TXBDC_MODE_ENABLE},
    {EMAC_MODE, EMAC_MODE_TDE},
    {EMAC_TXMODE, EMAC_TXMODE_ENABLE},

    // Memory related state machine shutdown
    {HCC_MODE, HCC_MODE_ENABLE},
    {WDMA_MODE, WDMA_MODE_ENABLE},
    {0, 0}

  };

  int i;
  int j;
  UInt32 value;

  for (i = 0; steps[i].reg != 0; i++) {

    clearBit(steps[i].reg, steps[i].bit);

    j = 4000;

    while (j != 0) {

      IODelay(10);

      value = readCSR(steps[i].reg);

      if ((value & steps[i].bit) == 0) {
        break;
      }

      j--;

    }

    if (j == 0) {
      DebugLog("0x%08X enable bit does not clear (0x%08X)",
               (unsigned int)steps[i].reg,
               (unsigned int)readCSR(steps[i].reg));
    }
  }

  writeCSR(FTQ_RESET, 0xFFFFFFFF);
  writeCSR(FTQ_RESET, 0);
} // stopAdapter()


void BCM5722D::initializePCIConfig()
{
  pciNub->setBusMasterEnable(true);
  pciNub->setMemoryEnable(true);

  UInt16 pmCapability;

  pmCapability = pciNub->extendedConfigRead16(kPCIPMCapabilities);

  magicPacketSupported =
      (pmCapability & kPCIPMCPMESupportFromD3Cold) ? true : false;

  pciNub->extendedConfigWrite16(kPCIPMCS, kPCIPMCSPMEStatus);

  IOSleep(10);
} // initializePCIConfig()


IOReturn BCM5722D::lockNVRAM()
{
  int i;

  writeCSR(NVM_SOFTARB, NVM_SOFTARB_REQ_SET1);

  for (i = 0; i < 1000; i++) {

    if (readCSR(NVM_SOFTARB) & NVM_SOFTARB_ARB_WON1) {
      break;
    }

    IODelay(10);

  }

  if (i == 1000) {

    writeCSR(NVM_SOFTARB, NVM_SOFTARB_REQ_CLR1);
    return kIOReturnBusy;

  }

  return kIOReturnSuccess;
} // lockNVRAM()


/*
 * Write MAC address to the MAC address register and configure
 * transmit random backoff seed.
 */
void BCM5722D::configureMACAddress()
{
  UInt32 value;

  value = (ethAddress.bytes[0] << 8 |
           ethAddress.bytes[1]);
  writeCSR(EMAC_MACADDR0_HI, value);

  value = (ethAddress.bytes[2] << 24 |
           ethAddress.bytes[3] << 16 |
           ethAddress.bytes[4] << 8 |
           ethAddress.bytes[5]);
  writeCSR(EMAC_MACADDR0_LO, value);

  UInt32 seed = (ethAddress.bytes[0] + ethAddress.bytes[1] +
                 ethAddress.bytes[2] + ethAddress.bytes[3] +
                 ethAddress.bytes[4] + ethAddress.bytes[4]) & 0x3FF;

  writeCSR(EMAC_TXRANDBACKOFF, seed);
} // configureMACAddress()


#pragma mark -
#pragma mark Memory/ring initialization


bool BCM5722D::allocateDescriptorMemory(IOBufferMemoryDescriptor **memory,
                                        IOByteCount size)
{
  // 5920G 2.5.0: rings and status block below 4 GB and page aligned, so no ring can
  // straddle a 4 GB line (tg3 4G overflow rule) and a 32-bit physical address is exact.
  *memory = IOBufferMemoryDescriptor::inTaskWithPhysicalMask(kernel_task,
              kIOMemoryPhysicallyContiguous, size, 0x00000000FFFFF000ULL);

  if (*memory && (*memory)->prepare() != kIOReturnSuccess) {

    (*memory)->release();
    *memory = 0;

  }

  return (*memory != 0);
} // allocateDescriptorMemory()


void BCM5722D::freeDescriptorMemory(IOBufferMemoryDescriptor **memory)
{
  if (*memory) {

    (*memory)->complete();
    (*memory)->release();
    *memory = 0;

  }
} // freeDescriptorMemory()


bool BCM5722D::allocateDriverMemory()
{
  bool success = false;   // 5920G 2.5.2: every "break" below left it uninitialised

  do {

    // Tx
    if (!allocateDescriptorMemory(&txMD, TX_RING_SIZE)) {

      Log("Unable to allocate descriptor memory for Tx use");
      break;

    }

    txBD = (BTxBufferDescriptor *)txMD->getBytesNoCopy();
    memset(txBD, 0, TX_RING_SIZE);

    txAddress = txMD->getPhysicalSegment(0, 0);

    // 5920G 2.5.0: page-sized TX segments (TSO packets run to 64 KB; a normal frame is
    // still one or two segments). The BD length field is 16 bits.
    txCursor = IOMbufNaturalMemoryCursor::withSpecification(PAGE_SIZE,
                                                            kTxMaxSegmentCount);

    // Rx
    if (!allocateDescriptorMemory(&rxMD, RX_RING_SIZE)) {

      Log("Unable to allocate descriptor memory for Rx use");
      break;

    }

    rxBD = (BRxBufferDescriptor *)rxMD->getBytesNoCopy();
    memset(rxBD, 0, RX_RING_SIZE);

    rxAddress = rxMD->getPhysicalSegment(0, 0);

    rxCursor = IOMbufNaturalMemoryCursor::withSpecification(kMaxPacketSize,
                                                            kRxMaxSegmentCount);

    // Rx Return
    if (!allocateDescriptorMemory(&rxReturnMD, RX_RING_SIZE)) {

      Log("Unable to allocate descriptor memory for Rx Return use");
      break;

    }

    rxReturnBD = (BRxBufferDescriptor *)rxReturnMD->getBytesNoCopy();
    memset(rxReturnBD, 0, RX_RING_SIZE);

    rxReturnAddress = rxReturnMD->getPhysicalSegment(0, 0);

    // Status Block
    if (!allocateDescriptorMemory(&statusBlockMD, STATUS_BLOCK_SIZE)) {

      IOLog("Unable to allocate descriptor memory for Status Block use");
      break;

    }

    statusBlock = (BStatusBlock *)statusBlockMD->getBytesNoCopy();
    memset(statusBlock, 0, STATUS_BLOCK_SIZE);

    statusBlockAddress = statusBlockMD->getPhysicalSegment(0, 0);

    success = true;

  } while (false);

  return success;
} // allocateDriverMemory()


bool BCM5722D::initTxRing()
{
  memset(txBD, 0, TX_RING_SIZE);

  writeMailbox(HPMBX_TXPIDX_LO, 0);

  txProducerIdx = txLocalConsumerIdx = 0;
  txFreeSlot = kTxSlots;                          // 5920G 2.5.9: was kTxBDCount

  return true;
} // initTxRing()


void BCM5722D::freeTxRing()
{
  int i;

  for (i = 0; i < kTxBDCount; i++) {

    if (txPacketArray[i] != 0) {

      freePacket(txPacketArray[i]);
      txPacketArray[i] = 0;

    }
  }
} // freeTxRing()


bool BCM5722D::initRxRing()
{
  int                  i;
  bool                 success = true;

  memset(rxBD, 0, RX_RING_SIZE);

  for (i = 0; i < kRxBDCount; i++) {

    if (rxPacketArray[i]) {
      continue;
    }

    rxPacketArray[i] = allocatePacket(kIOEthernetMaxPacketSize + 4);

    if (!rxPacketArray[i]) {
      success = false;   // 5920G 2.5.2: a half-filled ring was handed to the chip as a full one
      break;
    }

    if (!configureRxDescriptor(i)) {

      freePacket(rxPacketArray[i]);
      rxPacketArray[i] = 0;   // 5920G 2.5.2: the freed packet stayed in the array
      success = false;
      break;

    }
  }

  // 5920G 2.5.7: one empty slot. The chip was given producer kRxBDCount - 1, so the driver's copy starts there too;
  // starting at 0 made the first refill write 1 to the mailbox, moving the producer back.
  rxProducerIdx = kRxBDCount - 1;
  rxReturnConsumerIdx = 0;

  if (success) {
    writeMailbox(HPMBX_RXPIDX_LO, kRxBDCount - 1);
  }

  return success;
} // initRings()


void BCM5722D::freeRxRing()
{
  int i;

  for (i = 0; i < kRxBDCount; i++) {

    if (rxPacketArray[i]) {

      freePacket(rxPacketArray[i]);
      rxPacketArray[i] = 0;

    }
  }
} // freeRings()


/* Updates bd on rx std ring */
bool BCM5722D::configureRxDescriptor(UInt16 index,
                                     BOption options)
{
    IOPhysicalSegment    segment;
    BRxBufferDescriptor *bd;
    UInt32               count;
    bool                 updated = false;

    bd = &rxBD[index];

    switch (options) {
        case kBDOptionReuse:
            bd->flags = RXBDFLAG_PACKET_END;
            bd->length = rxSegmentLength[index];

            updated = true;
            break;

        default:
            count = rxCursor->getPhysicalSegmentsWithCoalesce(rxPacketArray[index],
                                                            &segment,
                                                            kRxMaxSegmentCount);

            if (count) {
                bd->addressHigh = HOSTADDRESS_HI(segment.location);
                bd->addressLow = HOSTADDRESS_LO(segment.location);
                bd->flags = RXBDFLAG_PACKET_END;
                bd->length = segment.length;
                bd->index = index;

                rxSegmentLength[index] = segment.length;

                updated = true;
            } else {
                /* In case getPhysicalSegmentsWithCoalesce() failed we must
                 * prepare the descriptor to be reused.
                 */
                bd->flags = RXBDFLAG_PACKET_END;
                bd->length = rxSegmentLength[index];
            }
            break;
    }
    return updated;
} // configureRxDescriptor()


#pragma mark -
#pragma mark Interrupt


bool BCM5722D::setupDriver(IOService *provider)
{
  transmitQueue = getOutputQueue();

  if (!transmitQueue) {
    return false;
  }

  IOWorkLoop *tWorkLoop = (IOWorkLoop *)getWorkLoop();

  if (!tWorkLoop) {
    return false;
  }

  interruptSource = IOInterruptEventSource::interruptEventSource(
      this, &BCM5722D::interruptAction,
      provider, 1);

  if (!interruptSource ||
      (tWorkLoop->addEventSource(interruptSource) != kIOReturnSuccess)) {

    Log("Failed to register interrupt source");
    return false;

  }

  interruptSource->enable();

  timerSource = IOTimerEventSource::timerEventSource(
      this, &BCM5722D::timeoutAction);

  if (!timerSource ||
      (tWorkLoop->addEventSource(timerSource) != kIOReturnSuccess)) {

    Log("Failed to register interrupt source");
    return false;

  }

  return true;
} // setupDriver()


void BCM5722D::enableInterrupts(bool active)
{
  if (active) {

    clearBit(BPCI_MISCHOSTCTL, BPCI_MISCHOSTCTL_MASKIRQOUT);
    setBit(BPCI_MISCHOSTCTL, BPCI_MISCHOSTCTL_CLEARINTA);
    writeMailbox(HPMBX_IRQ0_LO, 0);

    interruptEnabled = true;

  } else {

    setBit(BPCI_MISCHOSTCTL, BPCI_MISCHOSTCTL_MASKIRQOUT);
    writeMailbox(HPMBX_IRQ0_LO, 1);

    interruptEnabled = false;

  }
} // enableInterrupts()


void BCM5722D::interruptAction(OSObject *owner, IOInterruptEventSource *source, int count)
{
  ((BCM5722D *)owner)->interruptOccurred(source, count);
}


void BCM5722D::timeoutAction(OSObject *owner, IOTimerEventSource *source)
{
  ((BCM5722D *)owner)->timeoutOccurred(source);
}


void BCM5722D::interruptOccurred(IOInterruptEventSource *source, int count)
{
//DebugLog("enter statusBlock->statusWord=%x", statusBlock->statusWord);
    UInt32 statusTag;

    statusTag = statusBlock->statusTag << 24;

    if (statusBlock->statusWord & STATUS_WORD_LNKCHGD) {
        DebugLog("calling serviceLinkInterrupt statusBlock->statusWord=%x", statusBlock->statusWord);
        serviceLinkInterrupt();
    }

    UInt16 producerIdx = statusBlock->rxReturn1ProducerIdx;

    if (producerIdx != rxReturnConsumerIdx) {
        serviceRxInterrupt(producerIdx);
        BUMP_RXSTAT(interrupts);
    }

    UInt16 consumerIdx = statusBlock->txConsumerIdx;

    if (consumerIdx != txLocalConsumerIdx) {
        serviceTxInterrupt(consumerIdx);
        BUMP_TXSTAT(interrupts);
    }

    writeMailbox(HPMBX_IRQ0_LO, statusTag);
} // interruptOccurred()


void BCM5722D::timeoutOccurred(IOTimerEventSource *source)
{
  updateStatistics();

  // 5920G 2.5.0: workaround counter for Collect Logs (ioreg), only written when it moves
  static UInt32 publishedCopies = 0xFFFFFFFF;
  if (txCopiedPackets != publishedCopies) {
    publishedCopies = txCopiedPackets;
    setProperty("TX copies (DMA bug guard)", txCopiedPackets, 32);
  }

  // 5920G 2.5.1: the timer runs on the work loop, so the interrupt handler is not running now.
  if (adapterEnabled) {
    // 5920G 2.5.5 (on request; 29 Nov 20:21 10.11: link down, then nothing through a sleep and
    // a wake): the link state is otherwise only re-read on a link-change interrupt. If one is lost (after a wake, or a
    // PHY that changed state while its interrupt was masked), the interface stays down until the cable is pulled.
    // Every tick compares the PHY's latched-then-current link bit with what was reported, and re-runs the link handler
    // when they differ (tg3 polls the same way where it cannot trust the link interrupt).
    // Owner 2 Dec: "make sure the checks don't happen TOO often or interfere with sleep/wake": it rides the existing 5 s
    // watchdog (no new timer, no power assertion, nothing that keeps the laptop awake), is skipped unless the chip is in
    // its on state (no MII access around sleep), ignores an all-ones read (a chip not answering), and acts only when
    // two ticks in a row (5 - 10 s) disagree, so the normal 2 - 3 s renegotiation after a wake or replug is left alone.
    UInt16 bmsr = 0;
    bool phyRead = currentPowerState == 1 /* kPowerStateOn (PM.cpp) */ &&
                   readMII(PHY_MIISTAT, &bmsr) == kIOReturnSuccess &&
                   readMII(PHY_MIISTAT, &bmsr) == kIOReturnSuccess && bmsr != 0xFFFF;
    if (phyRead) {
      linkPollTicks++;                          // 5920G 2.5.8: proves the poll ran (ioreg "Link poll ticks")
    }
    if (phyRead && ((bmsr & PHY_MIISTAT_LINKSTAT) != 0) != (media.state == kLinkStateUp)) {
      if (++linkPollMiss >= 2) {
        linkPollMiss = 0;
        linkPollFixes++;
        serviceLinkInterrupt();
      }
    } else {
      linkPollMiss = 0;
    }

    /* 5920G 2.5.8 (10.9.5, 2.5.7: "Link down" and no link for 92 min with the cable in; 2.5.5: once 13 min to link):
       the driver restarted autoneg exactly once, in enable(). FreeBSD's mii layer retries it while there is no link
       (brgphy MII_TICK -> brgphy_mii_phy_auto, mii_phy_tick -> PHY_RESET + mii_phy_auto, every MII_ANEGTICKS_GIGE =
       17 s); tg3 re-runs tg3_phy_copper_begin on every link event without link. Here: after 20 s without link, restart
       autoneg; every second retry with a full PHY reset (BMCR reset, APD off, DSP fixes, auto-MDIX, wirespeed) first.
       Only while the PHY answers and reports no link; nothing runs while there is a link. -bcm5722d-noanretry turns
       it off. */
    if (phyRead && !(bmsr & PHY_MIISTAT_LINKSTAT) && media.state != kLinkStateUp) {
      linkDownMs += timerPeriodMs;
      if (!anRetryOff && linkDownMs >= 20000) {
        linkDownMs = 0;
        anRetries++;
        bool fullReset = (anRetries % 2) == 0;
        if (anRetries <= 3 || (anRetries % 30) == 0) {
          snapshotPHY(fullReset ? "no link for 20 s, PHY reset + autoneg restart" : "no link for 20 s, autoneg restart");
        }
        if (fullReset) {
          resetPHY();
          acknowledgeInterrupt();
        }
        restartAutoNegotiation();
      }
    } else {
      linkDownMs = 0;
    }

    // 5920G 2.5.8: a held link loss (serviceLinkInterrupt) is reported once it has lasted 3 s
    if (linkHoldPending) {
      if (media.state == kLinkStateUp) {
        linkHoldPending = false;
      } else if (++holdTicks >= holdLimit) {     // 5920G 2.5.9: 3, or 8 while a stuck send ring is being cleared
        linkHoldPending = false;
        linkReportedUp = false;
        linkLosses++;
        setLinkStatus(kIONetworkLinkValid, 0);
        IOLog("BCM5722D-5920G: no link for %u s, reported down (losses %u, held %u)\n",
              (unsigned)holdLimit, (unsigned)linkLosses, (unsigned)linkHeldFlaps);
        holdLimit = 3;
        reportLinkStatus();
      }
    }
    // a queue left stalled with free slots (belt and braces for the race fixed in outputPacket)
    if (queueStalled && txFreeSlot > 0) {
      queueStalled = false;
      txQueueKicks++;
      transmitQueue->service(IOBasicOutputQueue::kServiceAsync);
    }
    checkSendRing();
  }
  static UInt32 publishedPoll = 0xFFFFFFFF;
  if (linkPollFixes != publishedPoll) {
    publishedPoll = linkPollFixes;
    setProperty("Link changes found by the timer", linkPollFixes, 32);
  }
  // 5920G 2.5.8: link / PHY counters for Collect Logs
  static UInt32 publishedRetries = 0xFFFFFFFF, publishedMii = 0xFFFFFFFF, publishedLosses = 0xFFFFFFFF,
                publishedHeld = 0xFFFFFFFF;
  if (anRetries != publishedRetries) {
    publishedRetries = anRetries;
    setProperty("PHY autoneg restarts (timer)", anRetries, 32);
  }
  if (miiTimeouts != publishedMii) {
    publishedMii = miiTimeouts;
    setProperty("MII timeouts", miiTimeouts, 32);
  }
  if (linkLosses != publishedLosses) {
    publishedLosses = linkLosses;
    setProperty("Link losses reported", linkLosses, 32);
  }
  if (linkHeldFlaps != publishedHeld) {
    publishedHeld = linkHeldFlaps;
    setProperty("Link losses under 3 s (not reported)", linkHeldFlaps, 32);
  }
  setProperty("Link poll ticks", linkPollTicks, 32);
  static UInt32 publishedBad = 0xFFFFFFFF, publishedKicks = 0xFFFFFFFF, publishedStuck = 0xFFFFFFFF;
  if (rxChecksumBad != publishedBad) {
    publishedBad = rxChecksumBad;
    setProperty("RX checksum not good (left to the stack)", rxChecksumBad, 32);
  }
  if (txQueueKicks != publishedKicks) {
    publishedKicks = txQueueKicks;
    setProperty("TX queue restarts (timer)", txQueueKicks, 32);
  }
  if (txStuckEvents != publishedStuck) {
    publishedStuck = txStuckEvents;
    setProperty("TX ring idle with sends pending", txStuckEvents, 32);
  }
  static UInt32 publishedResets = 0xFFFFFFFF;
  if (txResets != publishedResets) {
    publishedResets = txResets;
    setProperty("Chip resets for a stuck send ring", txResets, 32);
  }

  timerPeriodMs = linkHoldPending ? 1000 : kWatchDogTimeout;   // 5920G 2.5.8: 1 s ticks while a loss is held
  timerSource->setTimeoutMS(timerPeriodMs);
} // timeoutOccurred()

/* 5920G 2.5.9: the send-ring watch, once per timer tick on the work loop (2.5.1 had it inside timeoutOccurred).
   Sends pending, link up and the chip's consumer index not moving:
     2 ticks in a row (10 - 15 s)  the doorbell again, as since 2.5.1
     3 ticks          (15 - 20 s)  recoverStuckTransmit(): tg3 resets the chip after 5 s (tg3_tx_timeout -> tg3_reset_task).
   Owner's 5920G, 10.11.6, 18 Dec 03:37:32 on 2.5.8: 93 sends pending, the doorbell rung once, nothing moved, and the
   file share was given up 76 s later. When a reset did not get a single send through, the next one waits 6, 12, 24, then
   48 ticks (4 min), so a network that blocks sending (pause frames) never makes this loop. */
void BCM5722D::checkSendRing()
{
  UInt16 hwConsumer = statusBlock->txConsumerIdx;
  bool pending = (txFreeSlot < (SInt16)kTxSlots) && (txProducerIdx != txLocalConsumerIdx);

  if (media.state == kLinkStateUp && !linkHoldPending) {
    holdLimit = 3;                                // link settled again after a chip reset
  }
  if (hwConsumer != txLastConsumer) {
    txResetsInRow = 0;                            // a send completed since the last tick
  }

  if (pending && media.state == kLinkStateUp && hwConsumer == txLastConsumer && hwConsumer == txLocalConsumerIdx) {
    UInt32 resetAt = 3U << (txResetsInRow < 4 ? txResetsInRow : 4);

    txStuckTicks++;
    if (txStuckTicks == 2) {
      txStuckEvents++;
      IOLog("BCM5722D-5920G: send ring idle 10 s with %d sends pending (producer %u, consumer %u): doorbell again\n",
            (int)kTxSlots - (int)txFreeSlot, txProducerIdx, hwConsumer);
      // 5920G 2.5.3: outputPacket runs under the queue's lock, not this gate. If it moved the producer while the
      // index was on its way to the chip, the chip would hold an older one: write until both agree (no lock, no wait)
      for (int k = 0; k < 3; k++) {
        UInt16 p = txProducerIdx;
        writeMailbox(HPMBX_TXPIDX_LO, p);
        if (p == txProducerIdx)
          break;
      }
      transmitQueue->service(IOBasicOutputQueue::kServiceAsync);
    } else if (txStuckTicks >= resetAt && !txResetOff && currentPowerState == 1 /* kPowerStateOn (PM.cpp) */) {
      if (recoverStuckTransmit()) {
        hwConsumer = 0;                           // the ring starts again at 0 (initTxRing)
      }
      txStuckTicks = 0;
    }
  } else {
    txStuckTicks = 0;
  }
  txLastConsumer = hwConsumer;
} // checkSendRing()


/* 5920G 2.5.9: stop, reset and restart the chip with the interface left up (tg3_reset_task). Work loop only, so neither
   interruptOccurred() nor enable() / disable() can run at the same time; outputPacket() runs outside the gate and is
   kept out by stopping the queue first, exactly as disable() does (stop() waits for a send that is under way).
   The chip steps are enable()'s, in enable()'s order. What differs:
     - packets still waiting in the queue stay there (no flush) and go out afterwards; those already on the ring are
       freed, and TCP sends them again
     - the receive buffers stay: only the descriptors are handed out again, so nothing is allocated and nothing can fail
     - the status block is cleared (tg3_chip_reset): its old consumer index would "complete" sends that never happened
     - the multicast filter goes back in (tg3 __tg3_set_rx_mode): the stack is not told about the reset
     - a link loss while the PHY negotiates again is held for 8 s instead of 3 before the stack hears of it
   false = nothing was done, the chip does not answer. */
bool BCM5722D::recoverStuckTransmit()
{
  UInt32 misc = readCSR(GCR_MISCCFG);

  if (misc == 0xFFFFFFFF) {
    txResetsInRow++;
    IOLog("BCM5722D-5920G: send ring stuck and the chip does not answer (registers read ffffffff), no reset\n");
    return false;
  }

  txResets++;
  txResetsInRow++;
  // what the chip says, before the reset wipes it: the producer it holds (is it ours?), pause state, DMA status, PCIe errors
  IOLog("BCM5722D-5920G: send ring still stuck, chip reset %u (%d pending, producer %u, chip has %u, tx status %08x, "
        "rdma %08x, wdma %08x, flow %08x, pcie %04x)\n",
        (unsigned)txResets, (int)kTxSlots - (int)txFreeSlot, txProducerIdx,
        (unsigned)(readMailbox(HPMBX_TXPIDX_LO) & 0xFFFF), (unsigned)readCSR(EMAC_TXSTATUS),
        (unsigned)readCSR(RDMA_STATUS), (unsigned)readCSR(WDMA_STATUS), (unsigned)readCSR(HCC_FLOWATTN),
        (unsigned)pciNub->extendedConfigRead16(PCIECAP_DEVSTAT));

  bool wasRunning = transmitQueue->stop();

  enableInterrupts(false);
  stopAdapter();
  resetPHY();
  resetAdapter();

  memset(statusBlock, 0, STATUS_BLOCK_SIZE);      // the chip is stopped: nothing writes here until HCC is on again
  __sync_synchronize();

  if (!initializeAdapter()) {
    IOLog("BCM5722D-5920G: the chip's buffer manager did not start after the reset\n");
  }

  configureMACAddress();
  writeCSR(EMAC_HASH_0, multicastHash[0]);
  writeCSR(EMAC_HASH_1, multicastHash[1]);
  writeCSR(EMAC_HASH_2, multicastHash[2]);
  writeCSR(EMAC_HASH_3, multicastHash[3]);

  // receive: same buffers and addresses, fresh flags and lengths; indexes as initRxRing() leaves them
  for (int i = 0; i < kRxBDCount; i++) {
    configureRxDescriptor(i, kBDOptionReuse);
  }
  rxProducerIdx = kRxBDCount - 1;
  rxReturnConsumerIdx = 0;
  __sync_synchronize();
  writeMailbox(HPMBX_RXPIDX_LO, kRxBDCount - 1);

  // send: free what the chip never sent, empty ring
  freeTxRing();
  initTxRing();
  queueStalled = false;

  clearStatistics();
  setBit(PCIE_TRANSCTL, PCIE_TRANSCTL_1SHOTMSI);
  enableInterrupts(true);

  advFixes = 0;
  linkDownMs = 0;
  holdLimit = 8;
  selectMedium(getSelectedMedium());
  serviceLinkInterrupt();

  if (wasRunning) {
    transmitQueue->start();                       // also sends what waited in the queue
  }
  return true;
} // recoverStuckTransmit()


void BCM5722D::serviceTxInterrupt(UInt16 consumerIdx)
{
    while (txLocalConsumerIdx != consumerIdx) {
        if (txPacketArray[txLocalConsumerIdx] != 0) {
            freePacket(txPacketArray[txLocalConsumerIdx]);
            txPacketArray[txLocalConsumerIdx] = 0;
        }
        OSIncrementAtomic16(&txFreeSlot);
        INCREMENT(txLocalConsumerIdx, kTxBDCount);
    }
    __sync_synchronize();                         // 5920G 2.5.1: slots freed before the flag is read
    if (queueStalled) {
        DebugLog("Restart stalled queue");
        queueStalled = false;
        transmitQueue->service(IOBasicOutputQueue::kServiceAsync);
    }
} // serviceTxInterrupt()


/**
 * @param producerIdx, Rx return ring producer index
 */
void BCM5722D::serviceRxInterrupt(UInt16 producerIdx)
{
    BRxBufferDescriptor *bd;
    mbuf_t               inputPacket;
    bool                 replaced;
    UInt16               packetLength;
    UInt32               checksumValidMask;

    while (rxReturnConsumerIdx != producerIdx) {
        bd = &rxReturnBD[rxReturnConsumerIdx];

        // 5920G 2.5.2: the index and length come from the chip; never use them unchecked
        if (bd->index >= kRxBDCount || !rxPacketArray[bd->index]) {
            BUMP_NETSTAT(inputErrors);
            goto serviceRxInterruptNext;
        }
        if (!(bd->flags & RXBDFLAG_FRAME_HAS_ERROR) &&
            (bd->length <= kIOEthernetCRCSize || bd->length > kIOEthernetMaxPacketSize + 4)) {
            BUMP_NETSTAT(inputErrors);
            configureRxDescriptor(bd->index, kBDOptionReuse);
            goto serviceRxInterruptNext;
        }

        if (bd->flags & RXBDFLAG_FRAME_HAS_ERROR) {
            BUMP_NETSTAT(inputErrors);

            if (bd->errorFlags & RXBDERROR_COLL_DETECT)    BUMP_RXSTAT(collisionErrors);
            if (bd->errorFlags & RXBDERROR_PHY_DECODE_ERR) BUMP_RXSTAT(phyErrors);
            if (bd->errorFlags & RXBDERROR_TRUNC_NO_RES)   BUMP_RXSTAT(resourceErrors);
            if (bd->errorFlags & RXBDERROR_GIANT_PKT_RCVD) BUMP_RXSTAT(overruns);
            if (bd->errorFlags & RXBDERROR_MAC_ABORT)      BUMP_RXSTAT(resets);

            configureRxDescriptor(bd->index, kBDOptionReuse);

            goto serviceRxInterruptNext;
        }

        packetLength = bd->length - kIOEthernetCRCSize;

        inputPacket = replaceOrCopyPacket(&rxPacketArray[bd->index], packetLength, &replaced);

        if (inputPacket == 0) {
            DebugLog("replaceOrCopyPacket returns 0");
            configureRxDescriptor(bd->index, kBDOptionReuse);
            BUMP_NETSTAT(inputErrors);

            goto serviceRxInterruptNext;
        }

        if (replaced) {
            if (!configureRxDescriptor(bd->index)) {
                DebugLog("configureRxDescriptor() failed");
                freePacket(rxPacketArray[bd->index]);
                rxPacketArray[bd->index] = inputPacket;
                inputPacket = 0;
                BUMP_NETSTAT(inputErrors);

                goto serviceRxInterruptNext;
            }
        } else {
            configureRxDescriptor(bd->index, kBDOptionReuse);
        }
        checksumValidMask = 0;

        // 5920G 2.5.1: the flags only say the chip summed the header / segment; the sums are in the
        // descriptor, and only 0xFFFF means good (Linux tg3_rx, FreeBSD bge_rxeof). 2.5.0 and every
        // BCM5722D before it marked every summed frame good, so a damaged segment went straight into
        // TCP (a broken download, a TLS error). Now anything else is left to the stack, which checks
        // it in software and drops it if it really is bad.
        if ((bd->flags & RXBDFLAG_IP_CHECKSUM) && bd->ipCksum == 0xFFFF) {
            checksumValidMask |= kChecksumIP;
        }

        if (bd->flags & RXBDFLAG_TCP_UDP_CHECKSUM) {
            if (bd->tcpUDPCksum == 0xFFFF) {
                checksumValidMask |= (bd->flags & RXBDFLAG_TCP_UDP_IS_TCP) ? kChecksumTCP : kChecksumUDP;
            } else {
                rxChecksumBad++;
            }
        }

        if (checksumValidMask) {
            setChecksumResult(inputPacket, kChecksumFamilyTCPIP, checksumValidMask, checksumValidMask);
        }

        if (bd->flags & RXBDFLAG_VLAN_TAG) {
            setVlanTag(inputPacket, bd->vlanTag);
        }

        netIface->inputPacket(inputPacket, packetLength, IONetworkInterface::kInputOptionQueuePacket);

        BUMP_NETSTAT(inputPackets);

serviceRxInterruptNext:

        INCREMENT(rxReturnConsumerIdx, kRxBDCount);
        INCREMENT(rxProducerIdx, kRxBDCount);
    }

    writeMailbox(HPMBX_RXR1IDX_LO, rxReturnConsumerIdx);
    writeMailbox(HPMBX_RXPIDX_LO, rxProducerIdx);

    netIface->flushInputQueue();
} // serviceRxInterrupt()


#pragma mark -
#pragma mark Statistics


void BCM5722D::clearStatistics()
{
  readCSR(RXSTAT_IFHCINOCTETS);
  readCSR(RXSTAT_ETHERSTATSFRAGMENTS);
  readCSR(RXSTAT_IFHCINUCASTPKTS);
  readCSR(RXSTAT_IFHCINMCASTPKTS);
  readCSR(RXSTAT_IFHCINBCASTPKTS);
  readCSR(RXSTAT_DOT3FCSERR);
  readCSR(RXSTAT_DOT3ALIGNMENTERR);
  readCSR(RXSTAT_XONPAUSEFRAMESRCVD);
  readCSR(RXSTAT_XOFFPAUSEFRAMESRCVD);
  readCSR(RXSTAT_MACCTLFRAMESRCVD);
  readCSR(RXSTAT_XOFFSTATEENTERED);
  readCSR(RXSTAT_DOT3FRAMESTOOLONGS);
  readCSR(RXSTAT_ETHERSTATSJABBERS);
  readCSR(RXSTAT_ETHERSTATSUNDERSZPKTS);

  readCSR(TXSTAT_IFHCOUTOCTETS);
  readCSR(TXSTAT_ETHERSTATSCOLLISIONS);
  readCSR(TXSTAT_OUTXONSENT);
  readCSR(TXSTAT_OUTXOFFSENT);
  readCSR(TXSTAT_DOT3INTERNALMACTXERR);
  readCSR(TXSTAT_DOT3SINGLECOLLFRAMES);
  readCSR(TXSTAT_DOT3MULTICOLLFRAMES);
  readCSR(TXSTAT_DOT3DEFERREDTX);
  readCSR(TXSTAT_DOT3EXCESSIVECOLL);
  readCSR(TXSTAT_DOT3LATECOLL);
  readCSR(TXSTAT_IFHCOUTUCASTPKTS);
  readCSR(TXSTAT_IFHCOUTMCASTPKTS);
  readCSR(TXSTAT_IFHCOUTBCASTPKTS);
  readCSR(TXSTAT_DOT3CARRIERSENSEERR);
  readCSR(TXSTAT_IFOUTDISCARDS);

  readCSR(0x00002250);   // RCVLPC_IN_DISCARDS_CNT (5920G 2.5.0)
  readCSR(0x00002254);   // RCVLPC_IN_ERRORS_CNT
} // clearStatistics()


#define UPDATE_STATISTICS(s, r) \
    do { \
      UInt32 value = readCSR((r)); \
      (s) += value; \
    } while (false)


// This function is called periodically
void BCM5722D::updateStatistics()
{
//  UPDATE_STATISTICS(RXSTAT_IFHCINOCTETS);
//  UPDATE_STATISTICS(RXSTAT_ETHERSTATSFRAGMENTS);
//  UPDATE_STATISTICS(RXSTAT_IFHCINUCASTPKTS);
//  UPDATE_STATISTICS(RXSTAT_IFHCINMCASTPKTS);
//  UPDATE_STATISTICS(RXSTAT_IFHCINBCASTPKTS);
  UPDATE_STATISTICS(ethernetStats->dot3StatsEntry.fcsErrors,
                    RXSTAT_DOT3FCSERR);
  UPDATE_STATISTICS(ethernetStats->dot3StatsEntry.alignmentErrors,
                    RXSTAT_DOT3ALIGNMENTERR);
//  UPDATE_STATISTICS(RXSTAT_XONPAUSEFRAMESRCVD);
//  UPDATE_STATISTICS(RXSTAT_XOFFPAUSEFRAMESRCVD);
//  UPDATE_STATISTICS(RXSTAT_MACCTLFRAMESRCVD);
//  UPDATE_STATISTICS(RXSTAT_XOFFSTATEENTERED);
  UPDATE_STATISTICS(ethernetStats->dot3StatsEntry.frameTooLongs,
                    RXSTAT_DOT3FRAMESTOOLONGS);
//  UPDATE_STATISTICS(RXSTAT_ETHERSTATSJABBERS);
  UPDATE_STATISTICS(ethernetStats->dot3RxExtraEntry.frameTooShorts,
                    RXSTAT_ETHERSTATSUNDERSZPKTS);

//  UPDATE_STATISTICS(TXSTAT_IFHCOUTOCTETS);
  UPDATE_STATISTICS(networkStats->collisions,
                    TXSTAT_ETHERSTATSCOLLISIONS);
//  UPDATE_STATISTICS(TXSTAT_OUTXONSENT);
//  UPDATE_STATISTICS(TXSTAT_OUTXOFFSENT);
  UPDATE_STATISTICS(ethernetStats->dot3StatsEntry.internalMacTransmitErrors,
                    TXSTAT_DOT3INTERNALMACTXERR);
  UPDATE_STATISTICS(ethernetStats->dot3StatsEntry.singleCollisionFrames,
                    TXSTAT_DOT3SINGLECOLLFRAMES);
  UPDATE_STATISTICS(ethernetStats->dot3StatsEntry.multipleCollisionFrames,
                    TXSTAT_DOT3MULTICOLLFRAMES);
  UPDATE_STATISTICS(ethernetStats->dot3StatsEntry.deferredTransmissions,
                    TXSTAT_DOT3DEFERREDTX);
  UPDATE_STATISTICS(ethernetStats->dot3StatsEntry.excessiveCollisions,
                    TXSTAT_DOT3EXCESSIVECOLL);
  UPDATE_STATISTICS(ethernetStats->dot3StatsEntry.lateCollisions,
                    TXSTAT_DOT3LATECOLL);
//  UPDATE_STATISTICS(TXSTAT_IFHCOUTUCASTPKTS);
//  UPDATE_STATISTICS(TXSTAT_IFHCOUTMCASTPKTS);
//  UPDATE_STATISTICS(TXSTAT_IFHCOUTBCASTPKTS);
  UPDATE_STATISTICS(ethernetStats->dot3StatsEntry.carrierSenseErrors,
                    TXSTAT_DOT3CARRIERSENSEERR);

  // 5920G 2.5.0 (tg3_periodic_fetch_stats): receive frames dropped for want of a buffer,
  // and receive-side MAC errors. Both clear on read like the MAC counters above.
  {
    UInt32 discards = readCSR(0x00002250);   // RCVLPC_IN_DISCARDS_CNT
    UInt32 errors   = readCSR(0x00002254);   // RCVLPC_IN_ERRORS_CNT
    ethernetStats->dot3StatsEntry.missedFrames += discards;
    ethernetStats->dot3StatsEntry.internalMacReceiveErrors += errors;
    networkStats->inputErrors += errors;
  }
//  UPDATE_STATISTICS(TXSTAT_IFOUTDISCARDS);

} // updateStatistics()


#pragma mark -
#pragma mark Reader/Writer methods


void BCM5722D::writeCSR(UInt32 offset, UInt32 value)
{
  OSWriteLittleInt32(csrBase, offset, value);
} // writeCSR()


UInt32 BCM5722D::readCSR(UInt32 offset)
{
  return OSReadLittleInt32(csrBase, offset);
} // readCSR()


void BCM5722D::clearBit(UInt32 offset, UInt32 bit)
{
  writeCSR(offset, readCSR(offset) & ~bit);
} // clearBit()


void BCM5722D::setBit(UInt32 offset, UInt32 bit)
{
  writeCSR(offset, readCSR(offset) | bit);
} // setBit()


void BCM5722D::writeMemoryIndirect(UInt32 offset, UInt32 value)
{
  writeCSR(BPCI_MEMWINBASEADDR, offset);
  writeCSR(BPCI_MEMWINDATA, value);
  writeCSR(BPCI_MEMWINBASEADDR, 0);
} // writeMemoryIndirect()


UInt32 BCM5722D::readMemoryIndirect(UInt32 offset)
{
  UInt32 value;

  writeCSR(BPCI_MEMWINBASEADDR, offset);
  value = readCSR(BPCI_MEMWINDATA);
  writeCSR(BPCI_MEMWINBASEADDR, 0);

  return value;
} // readMemoryIndirect()


/*
 * BCM5906 don't have high-priority mailboxes
 */
void BCM5722D::writeMailbox(UInt32 offset, UInt32 value)
{
  if (GET_ASICREV(asicRevision) == ASICREV_C) {
    offset += LPMBX_IRQ0_HI - HPMBX_IRQ0_HI;
  }

  writeCSR(offset, value);
} // writeMailbox()


UInt32 BCM5722D::readMailbox(UInt32 offset)
{
  if (GET_ASICREV(asicRevision) == ASICREV_C) {
    offset += LPMBX_IRQ0_HI - HPMBX_IRQ0_HI;
  }

  return readCSR(offset);
} // readMailbox()


#pragma mark -
#pragma mark Miscellaneous methods


UInt32 BCM5722D::computeEthernetCRC(const UInt8* address, int length)
{
  UInt32 remainder;
  UInt32 crc;
  int    i;
  int    j;

  crc = 0xFFFFFFFF;

  for (i = 0; i < length; i++) {

    crc ^= address[i];

    for (j = 0; j < 8; j++) {

      remainder = crc & 0x01;
      crc >>= 1;

      if (remainder) {
        crc ^= 0xEDB88320;
      }
    }
  }

  return ~crc;
} // computeEthernetCRC()
