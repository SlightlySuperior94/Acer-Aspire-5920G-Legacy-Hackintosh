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
#include "PHY.h"

#pragma mark -
#pragma mark Initialization/Reset/Fixes

bool BCM5722D::probePHY()
{
  UInt16 id1;
  UInt16 id2;

  // Set default value
  phyFlags           = 0;
  autoNegotiate      = true;
  currentMediumIndex = kMediumTypeIndexAuto;

  media.reset();

  readMII(PHY_ID1, &id1);
  readMII(PHY_ID2, &id2);

  /*
   * id1 = [OUI(3-18)]
   * id2 = [OUI(19-24)][Model(4-9)][Rev(0-3)]
   */
  phyID = ((id1 & 0xFFFF) << 10);
  phyID |= ((id2 & 0xFC00) << 16);
  phyID |= ((id2 & 0x03FF) << 0);

DebugLog("GET_ASICREV(asicRevision)=%x", GET_ASICREV(asicRevision));
  if (GET_ASICREV(asicRevision) != ASICREV_C) {
    phyFlags |= PHYFLAG_ETHERNET_WIRESPEED;
  } else {
    phyFlags |= PHYFLAG_FAST_ETHERNET;
  }

  if (deviceID == DEVICEID_BCM5755M) {
    phyFlags |= PHYFLAG_BUG_ADJUST_TRIM;
  }

  if (deviceID != DEVICEID_BCM5722) {
    phyFlags |= PHYFLAG_BUG_JITTER;
  }

DebugLog("PhyFlags = %x", phyFlags);
  return true;
} // probePHY()


bool BCM5722D::setupPHY()
{
DebugLog("enter");
  acknowledgeInterrupt();

  UInt16     miiStatus;
  UInt16     miiControl;

  readMII(PHY_MIISTAT, &miiStatus);
  readMII(PHY_MIISTAT, &miiStatus);

  /* 5920G 2.5.8: tg3_setup_copper_phy counts a link as up only when BMCR still has autoneg on and ADVERTISE /
     1000BASE-T control still hold what the driver wrote (tg3_phy_copper_an_config_ok); otherwise it re-runs
     tg3_phy_copper_begin. A link the bootcode or the previous system negotiated (e.g. 10 Mb WOL) is redone. */
  // at most twice per enable(), so a PHY that does not keep a bit can never hold the link down in a loop
  if ((miiStatus & PHY_MIISTAT_LINKSTAT) && advFixes < 2 && !advertisementMatches()) {
    advFixes++;
    snapshotPHY("link up with an advertisement the driver did not write");
    restartAutoNegotiation();
    miiStatus &= ~PHY_MIISTAT_LINKSTAT;
  }

  if (miiStatus & PHY_MIISTAT_LINKSTAT) {

    UInt16 auxStat;
    UInt16 local   = 0;
    UInt16 partner = 0;
    int    i;

    for (i = 0; i < 2000; i++) {

      readMII(PHY_AUXSTAT, &auxStat);

      if (auxStat & PHY_AUXSTAT_LINKSTAT) {
        break;
      }

      IODelay(10);

    }

    DebugLog("Auxillary status: %X", auxStat);

    resolveOperatingSpeedAndLinkDuplex(auxStat);

    readMII(PHY_MIICTL, &miiControl);

    if (autoNegotiate) {

        readMII(PHY_AUTONEGADVERT, &local);
        readMII(PHY_AUTONEGPARTNER, &partner);

    }

    if (media.duplex == kLinkDuplexFull) {
      setupFlowControl(local, partner);
    } else {
      media.flowControl = kFlowControlDisabled;
    }
  }

  media.state = ((miiStatus & PHY_MIISTAT_LINKSTAT)
                 ? kLinkStateUp : kLinkStateDown);

  configureMAC();

  writeCSR(EMAC_EVENT, EMAC_EVENT_LNKSTATECHGD);
  IODelay(40);

DebugLog("exit");
  return true;
} // setupPHY()


void BCM5722D::acknowledgeInterrupt()
{
  UInt16 miiStatus;

  writeCSR(EMAC_EVENT, 0);
  writeCSR(EMAC_STATUS, (EMAC_STATUS_CONFIGCHGD |
                         EMAC_STATUS_SYNCCHGD |
                         EMAC_STATUS_LNKSTATECHGD |
                         EMAC_STATUS_MICOMPLETION
                         ));
  IODelay(40);

  writeMII(PHY_AUXCTL, 0x02);

  readMII(PHY_IRQSTAT, &miiStatus);
  readMII(PHY_IRQSTAT, &miiStatus);

  if (!(phyFlags & PHYFLAG_FAST_ETHERNET)) {
    writeMII(PHY_IRQMASK, ~0);
  }
} // acknowledgeInterrupt()


void BCM5722D::configureMAC()
{
  macMode &= ~EMAC_MODE_PORTMODE_MASK;

  if (media.speed == kLinkSpeed10 || media.speed == kLinkSpeed100) {
    macMode |= EMAC_MODE_PORTMODE_MII;
  } else if (media.speed == kLinkSpeed1000) {
    macMode |= EMAC_MODE_PORTMODE_GMII;
  } else {

    if (phyFlags & PHYFLAG_FAST_ETHERNET) {
      macMode |= EMAC_MODE_PORTMODE_MII;
    } else {
      macMode |= EMAC_MODE_PORTMODE_GMII;
    }
  }

  macMode &= ~EMAC_MODE_HALFDUPLEX;

  if (media.duplex == kLinkDuplexHalf){
    macMode |= EMAC_MODE_HALFDUPLEX;
  }

  writeCSR(EMAC_MODE, macMode);
  IODelay(40);

  if (media.speed == kLinkSpeed1000 && media.duplex == kLinkDuplexHalf) {
    writeCSR(EMAC_TXLEN, 0x26FF);
  } else {
    writeCSR(EMAC_TXLEN, 0x2620);
  }
} // configureMAC()


IOReturn BCM5722D::resetPHY()
{
  IOReturn status;
  UInt16 mii;
  int i;

  if (GET_ASICREV(asicRevision) == ASICREV_C) {

    clearBit(GCR_MISCCFG, GCR_MISCCFG_PHYIDDQ);
    IODelay(40);

  }

  status = readMII(PHY_MIISTAT, &mii);
  status |= readMII(PHY_MIISTAT, &mii);

  if (status != kIOReturnSuccess) {
    return status;
  }

  status = writeMII(PHY_MIICTL, PHY_MIICTL_RESET);

  if (status != kIOReturnSuccess) {
    return status;
  }

  for (i = 0; i < 5000; i++) {

    if (readMII(PHY_MIICTL, &mii) == kIOReturnSuccess &&
        (mii & PHY_MIICTL_RESET) == 0) {

      IODelay(40);
      break;

    }

    IODelay(10);

  }

  if (i == 5000) {
    return kIOReturnBusy;
  }

  // 5920G 2.5.8: tg3_phy_reset -> tg3_phy_toggle_apd(tp, false) (no ENABLE_APD on a 5787: only 5784 / 57765+)
  if (!(phyFlags & PHYFLAG_FAST_ETHERNET)) {
    disableAutoPowerDown();
  }

  if (phyFlags & PHYFLAG_BUG_JITTER) {
    fixJitterBug();
  }

  if (phyFlags & PHYFLAG_BUG_ADJUST_TRIM) {
    fixAdjustTrim();
  }

  if (GET_ASICREV(asicRevision) == ASICREV_C) {
    writeMII(PHY5906_PTEST, 0x12);
  }

  enableAutoMDIX(true);
  enableEthernetAtWirespeed();

  return kIOReturnSuccess;
} // resetPHY()


void BCM5722D::enableLoopback()
{
  int i;
  UInt16 miiStatus;

  writeMII(PHY_MIICTL, PHY_MIICTL_LOOPBACK);

  for (i = 0; i < 1500; i++) {

    if (!(readMII(PHY_MIISTAT, &miiStatus) & PHY_MIISTAT_LINKSTAT)) {
      break;
    }

    IODelay(10);

  }
} // enableLoopback()


// #tg3
void BCM5722D::fixJitterBug()
{
  writeMII(PHY_AUXCTL, 0x0C00);
  writeMII(PHY_DSPADDR, 0x000A);
  writeMII(PHY_DSPRWPORT, 0x010B);
  writeMII(PHY_AUXCTL, 0x0400);
} // fixJitterBug()


// #tg3
void BCM5722D::fixAdjustTrim()
{
  writeMII(PHY_AUXCTL, 0x0C00);
  writeMII(PHY_DSPADDR, 0x000A);
  writeMII(PHY_DSPRWPORT, 0x110B);
  writeMII(PHY_TEST1, 0x0014);
  writeMII(PHY_AUXCTL, 0x0400);
} // fixAdjustTrim()


/* 5920G 2.5.8: tg3_phy_toggle_apd(tp, false), copper PHY: SCR5 with DLLAPD, then APD select with the 84 ms wake
   timer and APD_ENABLE clear (tg3.c tg3_phy_toggle_apd, tg3.h MII_TG3_MISC_SHDW_*) */
void BCM5722D::disableAutoPowerDown()
{
  writeMII(PHY_MISCSHDW, PHY_MISCSHDW_WREN | PHY_MISCSHDW_SCR5_SEL |
                         PHY_MISCSHDW_SCR5_LPED | PHY_MISCSHDW_SCR5_DLPTLM | PHY_MISCSHDW_SCR5_SDTL |
                         PHY_MISCSHDW_SCR5_C125OE | PHY_MISCSHDW_SCR5_DLLAPD);
  writeMII(PHY_MISCSHDW, PHY_MISCSHDW_WREN | PHY_MISCSHDW_APD_SEL | PHY_MISCSHDW_APD_WKTM_84MS);
} // disableAutoPowerDown()


/* 5920G 2.5.8: tg3_phy_copper_begin for autoneg: write the advertisement again and restart autoneg. Used where tg3
   would re-run it (a link with a foreign advertisement) and by the timer while the link stays down, as FreeBSD's
   brgphy / mii_phy_tick retry autoneg every MII_ANEGTICKS(_GIGE) seconds without link. */
void BCM5722D::restartAutoNegotiation()
{
  UInt16 fe = advFe;
  UInt16 ge = advGe;

  if (fe == 0) {
    fe = (PHY_AUTONEGADVERT_802_3 | PHY_AUTONEGADVERT_PAUSECAP |
          PHY_AUTONEGADVERT_10HD | PHY_AUTONEGADVERT_10FD |
          PHY_AUTONEGADVERT_100HD | PHY_AUTONEGADVERT_100FD);
    ge = (phyFlags & PHYFLAG_FAST_ETHERNET) ? 0 : (PHY_1000BASETCTL_ADVERTHD | PHY_1000BASETCTL_ADVERTFD);
    advFe = fe;
    advGe = ge;
  }

  writeMII(PHY_AUTONEGADVERT, fe);

  if (!(phyFlags & PHYFLAG_FAST_ETHERNET)) {
    writeMII(PHY_1000BASETCTL, ge);
  }

  writeMII(PHY_MIICTL, (PHY_MIICTL_AUTONEGENABLE | PHY_MIICTL_RESTARTAUTONEG));
} // restartAutoNegotiation()


/* 5920G 2.5.8: tg3_phy_copper_an_config_ok (speed bits only; pause bits follow the duplex). true when nothing is
   known yet or a read fails, so a flaky MDIO read never restarts autoneg by itself. */
bool BCM5722D::advertisementMatches()
{
  UInt16 bmcr, adv, gctl;
  const UInt16 speedMask = (PHY_AUTONEGADVERT_10HD | PHY_AUTONEGADVERT_10FD |
                            PHY_AUTONEGADVERT_100HD | PHY_AUTONEGADVERT_100FD);
  const UInt16 gigMask = (PHY_1000BASETCTL_ADVERTHD | PHY_1000BASETCTL_ADVERTFD);

  if (advFe == 0 || !autoNegotiate) {
    return true;
  }

  if (readMII(PHY_MIICTL, &bmcr) != kIOReturnSuccess || readMII(PHY_AUTONEGADVERT, &adv) != kIOReturnSuccess) {
    return true;
  }

  if (bmcr == 0xFFFF || adv == 0xFFFF) {
    return true;
  }

  if (!(bmcr & PHY_MIICTL_AUTONEGENABLE) || (adv & speedMask) != (advFe & speedMask)) {
    return false;
  }

  if (!(phyFlags & PHYFLAG_FAST_ETHERNET)) {
    if (readMII(PHY_1000BASETCTL, &gctl) != kIOReturnSuccess || gctl == 0xFFFF) {
      return true;
    }
    if ((gctl & gigMask) != (advGe & gigMask)) {
      return false;
    }
  }

  return true;
} // advertisementMatches()


/* 5920G 2.5.8: one line with the PHY state, in the kernel log and in ioreg ("PHY snapshot"), so a link that never
   comes up shows why: BMCR power-down / isolate / loopback bits, the advertisement, what the partner sent, the
   1000BASE-T master/slave fault and idle error count, the aux status, the ext control (transmit disable), the
   aux-control power register (super isolate / low power) and the misc register (wirespeed, auto-MDIX). */
void BCM5722D::snapshotPHY(const char *why)
{
  UInt16 bmcr = 0, bmsr = 0, adv = 0, lpa = 0, gctl = 0, gsts = 0, aux = 0, ext = 0, pwr = 0, misc = 0;
  char line[200];

  readMII(PHY_MIICTL, &bmcr);
  readMII(PHY_MIISTAT, &bmsr);
  readMII(PHY_MIISTAT, &bmsr);
  readMII(PHY_AUTONEGADVERT, &adv);
  readMII(PHY_AUTONEGPARTNER, &lpa);
  if (!(phyFlags & PHYFLAG_FAST_ETHERNET)) {
    readMII(PHY_1000BASETCTL, &gctl);
    readMII(PHY_1000BASETSTS, &gsts);
    readMII(PHY_AUXSTAT, &aux);
    readMII(PHY_EXTCTL, &ext);
    if (writeMII(PHY_AUXCTL, (0x2 << 12) | 0x7) == kIOReturnSuccess) {   // tg3_phy_auxctl_read(PWRCTL)
      readMII(PHY_AUXCTL, &pwr);
    }
    if (writeMII(PHY_AUXCTL, (0x7 << 12) | 0x7) == kIOReturnSuccess) {   // tg3_phy_auxctl_read(MISC)
      readMII(PHY_AUXCTL, &misc);
    }
  }

  snprintf(line, sizeof(line),
           "%s: bmcr %04x bmsr %04x adv %04x lpa %04x gctl %04x gsts %04x aux %04x ext %04x pwr %04x misc %04x mii-timeouts %u",
           why, bmcr, bmsr, adv, lpa, gctl, gsts, aux, ext, pwr, misc, (unsigned)miiTimeouts);
  IOLog("BCM5722D-5920G: PHY %s\n", line);
  setProperty("PHY snapshot", line);
} // snapshotPHY()


/* 5920G 2.5.8: tg3_setup_phy tail, ASPM_WORKAROUND ("[TG3]: Add ASPM workaround. ... performance problems caused by
   slow PCIE L1->L0 transitions on ICH8 platforms"): with link up the L1 entry threshold is set to its maximum, with
   link down the bootcode's value is put back. Only when the NVRAM config asks for it (NIC_SRAM_ASPM_DEBOUNCE) or
   with -bcm5722d-aspmfix. */
void BCM5722D::applyASPMWorkaround(bool linkUp)
{
  if (!aspmWorkaround) {
    return;
  }

  UInt32 val = readCSR(PCIE_PWRMGMT_THRESH);

  if (linkUp) {
    val |= PCIE_PWRMGMT_L1_THRESH_MASK;
  } else {
    val = (val & ~PCIE_PWRMGMT_L1_THRESH_MASK) | pwrMgmtThresh;
  }

  writeCSR(PCIE_PWRMGMT_THRESH, val);
} // applyASPMWorkaround()


#pragma mark -
#pragma mark Medium


void BCM5722D::addNetworkMedium(UInt32 type, UInt32 speed, UInt32 index)
{
  IONetworkMedium *medium;

  medium = IONetworkMedium::medium(type, speed, 0, index);

  if (medium) {

    IONetworkMedium::addMedium(mediumDict, medium);
    medium->release();

  }
} // addNetworkMedium()


void BCM5722D::probeMediaCapability()
{
  int count;

  if (phyFlags & PHYFLAG_FAST_ETHERNET) {
    count = kMediumTypeCount - 2;
  } else {
    count = kMediumTypeCount;
  }

  mediumDict = OSDictionary::withCapacity(count);

  addNetworkMedium(kIOMediumEthernetAuto, 0, kMediumTypeIndexAuto);

  addNetworkMedium(kIOMediumEthernet10BaseT | kIOMediumOptionHalfDuplex,
                   10 * MBit, kMediumTypeIndex10HD);
  addNetworkMedium(kIOMediumEthernet10BaseT | kIOMediumOptionFullDuplex,
                   10 * MBit, kMediumTypeIndex10FD);

  addNetworkMedium(kIOMediumEthernet100BaseTX | kIOMediumOptionHalfDuplex,
                   100 * MBit, kMediumTypeIndex100HD);
  addNetworkMedium(kIOMediumEthernet100BaseTX | kIOMediumOptionFullDuplex,
                   100 * MBit, kMediumTypeIndex100FD);

  if (!(phyFlags & PHYFLAG_FAST_ETHERNET)) {

    addNetworkMedium(kIOMediumEthernet1000BaseT | kIOMediumOptionHalfDuplex,
                     1000 * MBit, kMediumTypeIndex1000HD);
    addNetworkMedium(kIOMediumEthernet1000BaseT | kIOMediumOptionFullDuplex,
                     1000 * MBit, kMediumTypeIndex1000FD);

  }
} // setupMediaCapability()


IOReturn BCM5722D::setMedium(const IONetworkMedium *medium)
{
  UInt32 type;
  LinkSpeed changeSpeed = kLinkSpeedNone;
  LinkDuplex changeDuplex = kLinkDuplexNone;

  type = medium->getType();

  changeDuplex = ((type & kIOMediumOptionFullDuplex)
                  ? kLinkDuplexFull : kLinkDuplexHalf);

  switch (IOMediumGetSubType(type) + kIOMediumEthernet) {

    case kIOMediumEthernetAuto:
      DebugLog("Change medium: kIOMediumEthernetAuto");
      changeSpeed = kLinkSpeedNegotiate;
      changeDuplex = kLinkDuplexNegotiate;
      break;

    case kIOMediumEthernet10BaseT:
      DebugLog("Change medium: kIOMediumEthernet10BaseT");
      changeSpeed = kLinkSpeed10;
      break;

    case kIOMediumEthernet100BaseTX:
      DebugLog("Change medium: kIOMediumEthernet100BaseT");
      changeSpeed = kLinkSpeed100;
      break;

    case kIOMediumEthernet1000BaseT:
      DebugLog("Change medium: kIOMediumEthernet1000BaseT");
      changeSpeed = kLinkSpeed1000;
      break;
          
    default:
      DebugLog("ATTENTION: Change medium: %x unhandled", IOMediumGetSubType(type) + kIOMediumEthernet);
      changeSpeed = kLinkSpeedNegotiate;
      changeDuplex = kLinkDuplexNegotiate;
      break;

  }

  DebugLog("Change medium: %s",
           (changeDuplex == kLinkDuplexFull ? "kLinkDuplexFull" :
            (changeDuplex == kLinkDuplexHalf ? "kLinkDuplexHalf" :
             "kLinkDuplexNegotiate")));

  media.reset();

  if (autoNegotiate) {
    startAutoNegotiation(changeSpeed, changeDuplex);
  } else {
    forceLinkSpeedDuplex(changeSpeed, changeDuplex);
    currentMediumIndex = medium->getIndex();
  }

  return kIOReturnSuccess;
} // setMedium()


#pragma mark -
#pragma mark Link


inline UInt16 BCM5722D::resolvePauseAdvertisement(FlowControl flowControl)
{
  UInt16 advertise = 0;   // 5920G 2.5.8: was uninitialised for kFlowControlDisabled (garbage in ADVERTISE)

  switch (flowControl) {

    case kFlowControlRx:

      advertise = (PHY_AUTONEGADVERT_PAUSECAP |
                   PHY_AUTONEGADVERT_ASYMPAUSE
                   );

      break;

    case kFlowControlTx:

      advertise = PHY_AUTONEGADVERT_ASYMPAUSE;

      break;

    case kFlowControlSymmetric:

      advertise = PHY_AUTONEGADVERT_PAUSECAP;
          
    default:
      break;

  }

  return advertise;
} // resolvePauseAdvertisement()


void BCM5722D::setupFlowControl(UInt16 local, UInt16 partner)
{
  FlowControl flowControl = kFlowControlDisabled;

  if (media.duplex != kLinkDuplexFull) {
    goto setupFlowControlDone;
  }

  if (autoNegotiate) {

    if (local & partner & PHY_AUTONEGADVERT_PAUSECAP) {
      flowControl = kFlowControlSymmetric;
    } else if (local & partner & PHY_AUTONEGADVERT_ASYMPAUSE) {

      if (local & PHY_AUTONEGADVERT_PAUSECAP) {
        flowControl = kFlowControlRx;
      } else if (partner & PHY_AUTONEGADVERT_PAUSECAP) {
        flowControl = kFlowControlTx;
      }
    }
  } else {
    flowControl = media.flowControl;
  }

  DebugLog("flowControl: %d", flowControl);

setupFlowControlDone:

  txMode &= ~EMAC_TXMODE_FLOWCTL;
  rxMode &= ~EMAC_RXMODE_FLOWCTL;

  switch (flowControl) {
    case kFlowControlTx:
      txMode |= EMAC_TXMODE_FLOWCTL;
      break;
    case kFlowControlRx:
      rxMode |= EMAC_RXMODE_FLOWCTL;
      break;
    case kFlowControlSymmetric:
      txMode |= EMAC_TXMODE_FLOWCTL;
      rxMode |= EMAC_RXMODE_FLOWCTL;
    default:
      break;
  }

  writeCSR(EMAC_RXMODE, rxMode);
  writeCSR(EMAC_TXMODE, txMode);

  media.flowControl = flowControl;
} // setupFlowControl()


void BCM5722D::configureLinkAdvertisement(LinkSpeed linkSpeed,
                                          LinkDuplex linkDuplex)
{
  UInt16 advertiseFe = 0;
  UInt16 advertiseGe = 0;

  advertiseFe = PHY_AUTONEGADVERT_802_3;
  advertiseFe |= resolvePauseAdvertisement(media.flowControl);

  switch (linkSpeed) {

    case kLinkSpeedNegotiate:

      advertiseFe |= (PHY_AUTONEGADVERT_10FD |
                      PHY_AUTONEGADVERT_10HD |
                      PHY_AUTONEGADVERT_100FD |
                      PHY_AUTONEGADVERT_100HD
                      );


      if (!(phyFlags & PHYFLAG_FAST_ETHERNET)) {
        advertiseGe = (PHY_1000BASETCTL_ADVERTHD |
                       PHY_1000BASETCTL_ADVERTFD
                       );
      }
      break;

    case kLinkSpeed1000:

      if (linkDuplex == kLinkDuplexFull) {
        advertiseGe = PHY_1000BASETCTL_ADVERTFD;
      } else if (linkDuplex == kLinkDuplexHalf) {
        advertiseGe = PHY_1000BASETCTL_ADVERTHD;
      } else {
        advertiseGe = (PHY_1000BASETCTL_ADVERTFD |
                       PHY_1000BASETCTL_ADVERTHD
                       );
      }

      break;

    case kLinkSpeed100:

      if (linkDuplex == kLinkDuplexFull) {
        advertiseFe |= PHY_AUTONEGADVERT_100FD;
      } else if (linkDuplex == kLinkDuplexHalf) {
        advertiseFe |= PHY_AUTONEGADVERT_100HD;
      } else {
        advertiseFe |= (PHY_AUTONEGADVERT_100FD |
                        PHY_AUTONEGADVERT_100HD
                        );
      }

      break;

    case kLinkSpeed10:

      if (linkDuplex == kLinkDuplexFull) {
        advertiseFe |= PHY_AUTONEGADVERT_10FD;
      } else if (linkDuplex == kLinkDuplexHalf) {
        advertiseFe |= PHY_AUTONEGADVERT_10HD;
      } else {
        advertiseFe |= (PHY_AUTONEGADVERT_10FD |
                        PHY_AUTONEGADVERT_10HD
                        );
      }

      break;
          
      default:
          DebugLog("ATTENTION: unknown linkSpeed: %x", linkSpeed);
          break;

  }

  DebugLog("advertiseFe: %X", advertiseFe);
  writeMII(PHY_AUTONEGADVERT, advertiseFe);
  advFe = advertiseFe;                            // 5920G 2.5.8: kept for the autoneg check / retry
  advGe = advertiseGe;

  if (!(phyFlags & PHYFLAG_FAST_ETHERNET)) {
    DebugLog("advertiseGe: %X", advertiseGe);
    writeMII(PHY_1000BASETCTL, advertiseGe);

    DebugLog("calling serviceLinkInterrupt");
    serviceLinkInterrupt();
  }
} // configureLinkAdvertisement()


bool BCM5722D::startAutoNegotiation(LinkSpeed changeSpeed,
                                    LinkDuplex changeDuplex)
{
  if (changeSpeed != kLinkSpeedNegotiate) {
    Log("Advertising with limited capability, speed: %d MBps, %s duplex",
        changeSpeed, (changeDuplex == kLinkDuplexFull ? "full" : "half"));
  }

  configureLinkAdvertisement(changeSpeed, changeDuplex);

  UInt16 adv;
  readMII(PHY_AUTONEGADVERT, &adv);
  DebugLog("Adv reg: %X", adv);

  writeMII(PHY_MIICTL, (PHY_MIICTL_AUTONEGENABLE |
                        PHY_MIICTL_RESTARTAUTONEG));

  return true;
} // startAutoNegotiation()


bool BCM5722D::forceLinkSpeedDuplex(LinkSpeed changeSpeed,
                                    LinkDuplex changeDuplex)
{
  Log("Forcing link speed: %d MBps, %s duplex",
      changeSpeed, (changeDuplex == kLinkDuplexFull ? "full" : "half"));

  UInt16 miiCtl;

  switch (changeSpeed) {

    case kLinkSpeed10:
      miiCtl = PHY_MIICTL_SPEED_10;
      media.speed = kLinkSpeed10;

      break;

    case kLinkSpeed100:
      miiCtl = PHY_MIICTL_SPEED_100;
      media.speed = kLinkSpeed100;
      
      break;

    case kLinkSpeed1000:
      miiCtl = (PHY_MIICTL_SPEED_1000 |
                PHY_MIICTL_AUTONEGENABLE |
                PHY_MIICTL_RESTARTAUTONEG
                );
      media.speed = kLinkSpeed100;

      configureLinkAdvertisement(changeSpeed, changeDuplex);

      autoNegotiate = true;
      break;
          
    default:
      DebugLog("ATTENTION: unknown linkSpeed: %x", changeSpeed);
      break;

  }

  if (changeDuplex == kLinkDuplexFull) {
    miiCtl |= PHY_MIICTL_DUPLEX_FULL;
    media.duplex = kLinkDuplexFull;
  } else {
    media.duplex = kLinkDuplexHalf;
    media.flowControl = kFlowControlDisabled;
  }

  enableLoopback();

  writeMII(PHY_MIICTL, miiCtl);

  configureMAC();

  return true;
} // forceLinkSpeedDuplex()


void BCM5722D::resolveOperatingSpeedAndLinkDuplex(UInt16 status)
{
  switch (status & PHY_AUXSTAT_SPDDPLXMASK) {

    case PHY_AUXSTAT_10HD:

      media.speed = kLinkSpeed10;
      media.duplex = kLinkDuplexHalf;
      currentMediumIndex = kMediumTypeIndex10HD;

      break;

    case PHY_AUXSTAT_10FD:

      media.speed = kLinkSpeed10;
      media.duplex = kLinkDuplexFull;
      currentMediumIndex = kMediumTypeIndex10FD;

      break;

    case PHY_AUXSTAT_100HD:

      media.speed = kLinkSpeed100;
      media.duplex = kLinkDuplexHalf;
      currentMediumIndex = kMediumTypeIndex100HD;

      break;

    case PHY_AUXSTAT_100FD:

      media.speed = kLinkSpeed100;
      media.duplex = kLinkDuplexFull;
      currentMediumIndex = kMediumTypeIndex100FD;

      break;

    case PHY_AUXSTAT_1000HD:

      media.speed = kLinkSpeed1000;
      media.duplex = kLinkDuplexHalf;
      currentMediumIndex = kMediumTypeIndex1000HD;

      break;

    case PHY_AUXSTAT_1000FD:

      media.speed = kLinkSpeed1000;
      media.duplex = kLinkDuplexFull;
      currentMediumIndex = kMediumTypeIndex1000FD;

      break;

    default:
      DebugLog("ATTENTION: Unknown status: %x", status & PHY_AUXSTAT_SPDDPLXMASK);
      media.speed = kLinkSpeedNone;
      media.duplex = kLinkDuplexNone;

      break;

  }
} // resolveOperatingSpeedAndLinkDuplex()


// #tg3
void BCM5722D::enableAutoMDIX(bool active)
{
  UInt16 phy;

  if (phyFlags & PHYFLAG_FAST_ETHERNET) {

    UInt16 ephy;

    if (readMII(PHY5906_TEST, &ephy) == kIOReturnSuccess) {

      writeMII(PHY5906_TEST, ephy | PHY5906_TEST_SHADOW);

      if (readMII(PHY5906_MISCCTL, &phy) == kIOReturnSuccess) {

        if (active) {
          phy |= PHY5906_MISCCTL_AUTOMDIX;
        } else {
          phy &= ~PHY5906_MISCCTL_AUTOMDIX;
        }

        writeMII(PHY5906_TEST, ephy);

      }

      writeMII(PHY5906_TEST, ephy);

    }
  } else {

    phy = (PHY_AUXCTL_MISCCTL | PHY_AUXCTL_MISCCTL_READ);

    if (writeMII(PHY_AUXCTL, phy) == kIOReturnSuccess &&
        readMII(PHY_AUXCTL, &phy) == kIOReturnSuccess) {

      if (active) {
        phy |= PHY_AUXCTL_MISCCTL_AUTOMDIX;
      } else {
        phy &= ~PHY_AUXCTL_MISCCTL_AUTOMDIX;
      }

      phy |= PHY_AUXCTL_MISCCTL_WRITE;
      writeMII(PHY_AUXCTL, phy);

    }
  }
} // enableAutoMDIX()


// #tg3 - tg3_phy_set_wirespeed
void BCM5722D::enableEthernetAtWirespeed()
{
  IOReturn status;
  UInt16 value;

  if (!(phyFlags & PHYFLAG_ETHERNET_WIRESPEED)) {
    return;
  }

  status = writeMII(PHY_AUXCTL, 0x7007);
  status &= readMII(PHY_AUXCTL, &value);

  if (status == kIOReturnSuccess) {
    writeMII(PHY_AUXCTL, (value | (1 << 15) | (1 << 4)));
  }
} // enableEthernetAtWirespeed()


inline void BCM5722D::reportLinkStatus()
{
  static bool saidDown = false;   // 5920G 2.5.3: "Link down" once per loss of link, not once per poll that finds it down
  if (media.state == kLinkStateUp) {
    saidDown = false;
    Log("Link up: %d MBps, %s duplex. Flow control: %s",
        media.speed,
        (media.duplex == kLinkDuplexFull ? "full" : "half"),
        (media.flowControl == kFlowControlDisabled ? "disabled" :
         (media.flowControl == kFlowControlSymmetric ? "symmetric" :
          (media.flowControl == kFlowControlTx ? "Tx" : "Rx"))));
  } else if (!saidDown) {
    saidDown = true;
    Log("Link down");
  }
} // reportLinkStatus()


#pragma mark -
#pragma mark Interrupt handling


void BCM5722D::serviceLinkInterrupt()
{
DebugLog("enter");
  statusBlock->statusWord &= ~STATUS_WORD_LNKCHGD;

  setupPHY();

  applyASPMWorkaround(media.state == kLinkStateUp);   // 5920G 2.5.8

  if (media.state == kLinkStateUp) {
    linkDownMs = 0;
    if (linkHoldPending) {
      // 5920G 2.5.8: the link came back inside the hold: the stack never saw it go (no DHCP / ARP restart)
      linkHoldPending = false;
      linkHeldFlaps++;
      IOLog("BCM5722D-5920G: link back within %u s, loss not reported (held losses %u)\n",
            (unsigned)holdTicks + 1, (unsigned)linkHeldFlaps);
    }
    setLinkStatus(kIONetworkLinkValid | kIONetworkLinkActive,
                  IONetworkMedium::getMediumWithIndex(mediumDict,
                                                      currentMediumIndex));
    linkReportedUp = true;
  } else if (linkReportedUp && adapterEnabled && !linkHoldOff) {
    /* 5920G 2.5.8 (2.5.5 on 10.9.5: 2 - 4 s link losses every 15 - 40 min, no error counters): a loss is reported only
       when it lasts 3 s (timeoutOccurred, 1 s ticks while held). A renegotiation shorter than that leaves the
       interface, its address and its TCP connections alone. -bcm5722d-nohold reports at once, as before. */
    if (!linkHoldPending) {
      linkHoldPending = true;
      holdTicks = 0;
      snapshotPHY("link lost");
      timerPeriodMs = 1000;
      timerSource->setTimeoutMS(timerPeriodMs);
    }
    return;
  } else {
    if (linkReportedUp) {
      linkLosses++;
    }
    linkHoldPending = false;
    linkReportedUp = false;
    setLinkStatus(kIONetworkLinkValid, 0);
  }

  reportLinkStatus();
DebugLog("exit");
} // serviceLinkInterrupt()


#pragma mark -
#pragma mark Reader/Writer methods


IOReturn BCM5722D::writeMII(UInt8 reg, UInt16 value)
{
//DebugLog("enter");
  UInt32 miMode;
  UInt32 miComm;
  int i;

  miMode = readCSR(EMAC_MIMODE);

  if (miMode & EMAC_MIMODE_PORTPOLL) {
//DebugLog("writeCSR(EMAC_MIMODE, miMode & ~EMAC_MIMODE_PORTPOLL);");
    writeCSR(EMAC_MIMODE, miMode & ~EMAC_MIMODE_PORTPOLL);
    IODelay(40);

  }

  writeCSR(EMAC_MICOMM, (EMAC_MICOMM_CMD_WRITE |
                         EMAC_MICOMM_START |
                         EMAC_MICOMM_PHY(1) |
                         EMAC_MICOMM_REG(reg) |
                         value
                         ));

  for (i = 0; i < 5000; i++) {

    IODelay(10);

    if (!(readCSR(EMAC_MICOMM) & EMAC_MICOMM_BUSY)) {

      IODelay(5);
      miComm = readCSR(EMAC_MICOMM);
      break;

    }

  }

  if (miMode & EMAC_MIMODE_PORTPOLL) {

//DebugLog("writeCSR(EMAC_MIMODE, miMode);");
    writeCSR(EMAC_MIMODE, miMode);
    IODelay(40);

  }

  if (i == 5000) {
DebugLog("exit kIOReturnBusy");
    miiTimeouts++;                                // 5920G 2.5.8
    return kIOReturnBusy;
  }

//DebugLog("exit kIOReturnSuccess");
  return kIOReturnSuccess;
} // writeMII()


IOReturn BCM5722D::readMII(UInt8 reg, UInt16 *value)
{
  UInt32 miMode;
  UInt32 miComm;
  int i;

  miMode = readCSR(EMAC_MIMODE);

  if (miMode & EMAC_MIMODE_PORTPOLL) {

    writeCSR(EMAC_MIMODE, miMode & ~EMAC_MIMODE_PORTPOLL);
    IODelay(40);

  }

  writeCSR(EMAC_MICOMM, (EMAC_MICOMM_CMD_READ |
                         EMAC_MICOMM_START |
                         EMAC_MICOMM_PHY(1) |
                         EMAC_MICOMM_REG(reg)
                         ));

  for (i = 0; i < 5000; i++) {

    IODelay(10);

    if (!(readCSR(EMAC_MICOMM) & EMAC_MICOMM_BUSY)) {

      IODelay(5);
      miComm = readCSR(EMAC_MICOMM);
      break;

    }

  }

  if (miMode & EMAC_MIMODE_PORTPOLL) {

    writeCSR(EMAC_MIMODE, miMode);
    IODelay(40);

  }

  if (i == 5000) {

    *value = 0;
    miiTimeouts++;                                // 5920G 2.5.8

    return kIOReturnBusy;

  }

  *value = miComm & EMAC_MICOMM_DATA;

  return kIOReturnSuccess;
} // readMII()

