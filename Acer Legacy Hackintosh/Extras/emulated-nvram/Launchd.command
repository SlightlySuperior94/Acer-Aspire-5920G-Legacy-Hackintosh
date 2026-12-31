#!/bin/bash

#
# Copyright © 2022 Mike Beaton. All rights reserved.
# SPDX-License-Identifier: BSD-3-Clause
#
# Examine log at /var/log/org.acidanthera.nvramhook.launchd/launchd.log.
#
# Script can run immediately or be installed as daemon or logout hook. Installs as
# launch daemon on Yosemite and above, which is the only supported approach that on
# shutdown reads NVRAM after macOS installer vars are set, in more recent macOS
# installers (e.g. Monterey).
#
# Non-installed script can be run directly as 'daemon', 'agent' or 'logout' hook by
# specifying one of those options on the command line. For 'logout' this saves NVRAM
# immediately, for 'daemon' or 'agent' this waits to be terminated e.g. CTRL+C before
# saving.
#
# Credits:
#  - Rodion Shingarev (with additional contributions by vit9696 and PMheart) for
#    original LogoutHook.command
#  - Rodion Shingarev for nvramdump command
#  - Mike Beaton for this script
#

if [ "$(/usr/bin/id -u)" = "0" ] ; then sudo() { "$@" ; } ; fi

usage() {
  echo "Usage: ${SELFNAME} [install|uninstall|status] [logout|daemon|agent|both]"
  echo "  - [install|uninstall] without type uses recommended type for macOS version"
  echo "  - 'status' shows status of agent, daemon and logout hook"
  echo "  - 'status daemon' or 'status agent' give additional detail"
  echo ""
}

# Non-sudo log only if agent will use it, so logfile has been chmod-ed at install.
# If only daemon or logout hook will use it, explicit sudo required at install
# time, but harmless when running.
doLog() {
  if [ ! "$AGENT" = "1" ] ; then
    # macOS recreates this for daemon at reboot, but preferable
    # to continue logging immediately after any log cleardown,
    # also never recreated except for this with logout hook
    sudo mkdir -p "${LOGDIR}"

    # 'sudo tee' to write to log file as root (could also 'sh -c') for installation steps;
    # will be root anyway when running installed as daemon or logout hook
    if [ ! "${LOG_PREFIX}" = "" ] ; then
      sudo tee -a "${LOGFILE}" > /dev/null << EOF
$(date +"${DATEFORMAT}") (${LOG_PREFIX}) ${1}
EOF
    else
      sudo tee -a "${LOGFILE}" > /dev/null << EOF
${1}
EOF
    fi
  else
    # non-sudo copy, could simplify
    if [ ! "${LOG_PREFIX}" = "" ] ; then
      tee -a "${LOGFILE}" > /dev/null << EOF
$(date +"${DATEFORMAT}") (${LOG_PREFIX}) ${1}
EOF
    else
      tee -a "${LOGFILE}" > /dev/null << EOF
${1}
EOF
    fi
  fi

  if [ ! "$INSTALLED" = "1" ] ; then
    echo "${1}"
  fi
}

abort() {
  doLog "Fatal error: ${1}"
  exit 1
}

# abort without logging or requiring sudo
earlyAbort() {
  echo "Fatal error: ${1}" > /dev/stderr
  exit 1
}

getDarwinMajorVersion() {
  darwin_ver=$(uname -r)
  # Cannot add -r in earlier macOS
  # shellcheck disable=SC2162
  IFS="." read -a darwin_ver_array <<< "$darwin_ver"
  echo "${darwin_ver_array[0]}"
}

installLog() {
  if [ ! -d "${LOGDIR}" ] ; then
    # We intentionally don't use -p as something is probably
    # weird if parent dirs don't exist here
    sudo mkdir "${LOGDIR}" || abort "Failed to mkdir for logfile!"
  fi

  if [ ! -f "${LOGFILE}" ] ; then
    sudo touch "${LOGFILE}" || abort "Failed to touch logfile!"
  fi

  if [ "$AGENT" = "1" ] ; then
    sudo chmod 666 "${LOGFILE}" || abort "Failed to chmod logfile!"
  fi
}

install() {
  FAIL="Failed to install!"

  if [ ! -d "${PRIVILEGED_HELPER_TOOLS}" ] ; then
    sudo mkdir "${PRIVILEGED_HELPER_TOOLS}" || abort "${FAIL}"
  fi

  # Copy executable files into place.
  sudo cp "${SELFNAME}" "${HELPER}" || abort "${FAIL}"
  sudo cp "$(dumpBinaryName)" "${NVRAMDUMP}"  || abort "${FAIL}"
  sudo chmod 755 "${NVRAMDUMP}" || abort "${FAIL}"
  # Acer (X2): cp keeps the download quarantine flag, and macOS 10.15+ then refuses the saver (10.4 has no xattr)
  sudo xattr -d com.apple.quarantine "${HELPER}" 2>/dev/null
  sudo xattr -d com.apple.quarantine "${NVRAMDUMP}" 2>/dev/null

  # Install logout hook.
  if [ "$LOGOUT" = "1" ] ; then
    sudo defaults write com.apple.loginwindow LogoutHook "${HELPER}" || abort "${FAIL}"
  fi

  if [ "$DAEMON" = "1" ] ; then
    # Make customised Launchd.command.plist for daemon.
    if [ "$BOTH" = "1" ] ; then
      LAUNCHFILE_DAEMON="${LAUNCHFILE_DAEMON} (1 of 2)"
    fi
    if [ -f "$LAUNCHFILE_DAEMON" ] ; then
      sudo rm "$LAUNCHFILE_DAEMON" || abort "${FAIL}"
    fi
    sudo ln -s "$(which sh)" "$LAUNCHFILE_DAEMON" || abort "${FAIL}"
    PLTMP=$(mktemp /tmp/Launchd.XXXXXX) && chmod 644 "$PLTMP" || abort "${FAIL}"     # instmp2: not a fixed name
    sed "s/\$LABEL/${ORG}.daemon/g;s/\$HELPER/$(sed 's/\//\\\//g' <<< "$HELPER")/g;s/\$PARAM/${DAEMON_PARAMS}/g;s/\$LOGFILE/$(sed 's/\//\\\//g' <<< "$LOGFILE")/g;s/\$LAUNCHFILE/$(sed 's/\//\\\//g' <<< "$LAUNCHFILE_DAEMON")/g" "Launchd.command.plist" > "$PLTMP" || abort "${FAIL}"
    sudo cp "$PLTMP" "${DAEMON_PLIST}" || abort "${FAIL}"
    rm -f "$PLTMP"

    # Launch already installed daemon.
    sudo launchctl load "${DAEMON_PLIST}" || abort "${FAIL}"
  fi

  if [ "$AGENT" = "1" ] ; then
    # Make customised Launchd.command.plist for agent.
    if [ "$BOTH" = "1" ] ; then
      LAUNCHFILE_AGENT="${LAUNCHFILE_AGENT} (2 of 2)"
    fi
    if [ -f "$LAUNCHFILE_AGENT" ] ; then
      sudo rm "$LAUNCHFILE_AGENT" || abort "${FAIL}"
    fi
    sudo ln -s "$(which sh)" "$LAUNCHFILE_AGENT" || abort "${FAIL}"
    PLTMP=$(mktemp /tmp/Launchd.XXXXXX) && chmod 644 "$PLTMP" || abort "${FAIL}"     # instmp2: not a fixed name
    sed "s/\$LABEL/${ORG}.agent/g;s/\$HELPER/$(sed 's/\//\\\//g' <<< "$HELPER")/g;s/\$PARAM/${AGENT_PARAMS}/g;s/\$LOGFILE/$(sed 's/\//\\\//g' <<< "$LOGFILE")/g;s/\$LAUNCHFILE/$(sed 's/\//\\\//g' <<< "$LAUNCHFILE_AGENT")/g" "Launchd.command.plist" > "$PLTMP" || abort "${FAIL}"
    sudo cp "$PLTMP" "${AGENT_PLIST}" || abort "${FAIL}"
    rm -f "$PLTMP"

    # Launch already installed agent.
    sudo launchctl bootstrap "gui/${AGENT_UID}" "${AGENT_PLIST}" || abort "${FAIL}"
  fi

  echo "Installed."
}

uninstall() {
  UNINSTALLED=1

  if [ "$DAEMON" = "1" ] || [ "$AGENT" = "1" ] ; then
    if [ "$DAEMON_PID" = "" ] ; then
      UNINSTALLED=2
      if [ ! "$INSTALL" = "1" ] && [ "$DAEMON" = "1" ] ; then
        echo "Daemon was not installed!" > /dev/stderr
      fi
    else
      # Place special value in saved device node so that nvram.plist is not updated at uninstall
      sudo /usr/sbin/nvram "${BOOT_NODE}=null" || abort "Failed to save null boot device!"
      sudo launchctl unload "${DAEMON_PLIST}" || UNINSTALLED=0
      DAEMON_PID=
    fi
    sudo rm -f "${DAEMON_PLIST}"
    sudo rm -f "${LAUNCHFILE_DAEMON}"*
  fi

  if [ "$AGENT" = "1" ] || [ "$DAEMON" = "1" ] ; then
    if [ "$AGENT_PID" = "" ] ; then
      UNINSTALLED=2
      if [ ! "$INSTALL" = "1" ] && [ "$AGENT" = "1" ] ; then
        echo "Agent was not installed!" > /dev/stderr
      fi
    else
      # Place special value in saved device node so that nvram.plist is not updated at uninstall
      sudo /usr/sbin/nvram "${BOOT_NODE}=null" || abort "Failed to save null boot device!"
      sudo launchctl bootout "${AGENT_ID}" || UNINSTALLED=0
      AGENT_PID=
    fi
    sudo rm -f "${AGENT_PLIST}"
    sudo rm -f "${LAUNCHFILE_AGENT}"*
  fi

  if [ "$LOGOUT" = "1" ] ; then
    if [ "$LOGOUT_HOOK" = "" ] ; then
      UNINSTALLED=2
      echo "Logout hook was not installed!" > /dev/stderr
    else
      sudo defaults delete com.apple.loginwindow LogoutHook || UNINSTALLED=0
      LOGOUT_HOOK=
    fi
  fi

  if [ "$DAEMON_PID"  = "" ] &&
     [ "$AGENT_PID"   = "" ] &&
     [ "$LOGOUT_HOOK" = "" ] ; then
    sudo rm -f "${HELPER}"
    sudo rm -f "${NVRAMDUMP}"
  fi

  if [ ! "$INSTALL" = "1" ] ; then
    if [ "$UNINSTALLED" = "0" ] ; then
      echo "Could not uninstall!"
    elif [ "$UNINSTALLED" = "1" ] ; then
      echo "Uninstalled."
    fi
  fi
}

status() {
  if [ "$DAEMON" = "1" ] ; then
    # Detailed info on daemon.
    sudo launchctl print "$DAEMON_ID"
  elif [ "$AGENT" = "1" ] ; then
    # Detailed info on agent.
    sudo launchctl print "$AGENT_ID"
  else
    echo "Daemon pid = ${DAEMON_PID}"
    echo "Agent pid = ${AGENT_PID}"
    if [ ! "$BOTH" = "1" ] ; then
      echo "LogoutHook = ${LOGOUT_HOOK}"
    fi
  fi
}

# On earlier macOS (at least Mojave in VMWare) there is an intermittent
# problem where msdos/FAT kext is occasionally not available when we try
# to mount the drive on daemon exit; mounting and unmounting on daemon
# start here fixes this.
# Doing this introduces a different problem, since this early mount sometimes
# fails initially, however (as with 'diskutil info' above) in that case the
# script gets restarted by launchd after ~5s, and eventually either succeeds or
# finds the drive already mounted (when applicable, i.e. not marked as ESP).
#
# On later macOS (Sonoma) this problem recurs, and the strategy of co-ordinated
# daemon and user agent was introduced to handle this (see saveNvram()):
#
# At startup:
#  - daemon waits to see agent
#  - daemon mounts ESP
#  - daemon kills agent, then waits 1s
#  - agent:
#   o traps kill
#   o touches nvram.plist (which forces kext to be loaded)
#   o exits
#  - after 1s wait daemon unmounts ESP
#
# At shutdown:
#  - daemon mounts ESP and writes nvram.plist
#   o this only works if the above palaver at startup has happened recently
#
earlyMount() {
  mount_path=$(mount | sed -n "s:${node} on \(.*\) (.*$:\1:p")
  if [ ! "${mount_path}" = "" ] ; then
    doLog "Early mount not needed, already mounted at ${mount_path}"
  else
    # 1529l (28 Nov 01:26, 10.11.6, a start-up that waited 107 s for its drivers): "Volume on disk0s1 timed out waiting
    # to mount" / "Fatal error: Early mount failed!" three times, launchd starting the daemon again each time. It now
    # waits here and tries again (six tries, 5 s apart) and takes a mount someone else made in the meantime.
    tries=0
    until sudo /usr/sbin/diskutil mount "${node}" 1>/dev/null 2>&1 ; do
      tries=$((tries + 1))
      mount_path=$(mount | sed -n "s:${node} on \(.*\) (.*$:\1:p")
      if [ ! "${mount_path}" = "" ] ; then
        doLog "Early mount not needed after all, mounted at ${mount_path}"
        return
      fi
      [ ${tries} -ge 6 ] && abort "Early mount failed!"
      [ ${tries} = 1 ] && doLog "Early mount: ${node} is not ready yet, trying again"
      sleep 5 & wait
    done
    sleep 1 & wait
    sudo /usr/sbin/diskutil unmount "${node}" 1>/dev/null || abort "Early unmount failed!"
    doLog "Early mount/unmount succeeded"
  fi
}

# Acer 5920G (10 Dec 2026, Startup Disk on 10.5.8): "diskutil info <GPT partition UUID>" works from 10.6 on only; the
# 10.4 / 10.5 diskutil knows device nodes, mount points and volume UUIDs. Leopard's logout hook therefore failed every
# time with "Cannot access device node!" (and its install said "not attached now"), so nothing chosen on 10.4 / 10.5
# ever reached nvram.plist. Fallback: IOMedia's "UUID" property (IOGUIDPartitionScheme sets it on 10.5, and on 10.4
# where present); else the partition number and size from OpenCore's boot-path HD() node.
# $1 = GPT partition UUID; prints /dev/diskXsY or nothing.
nodeForUUID() {
  local n p sz s
  n="$(/usr/sbin/diskutil info "${1}" 2>/dev/null | sed -n 's/.*Device Node: *//p')"
  if [ -n "${n}" ] ; then
    echo "${n}"
    return
  fi
  p="$(/usr/sbin/nvram "${BOOT_PATH}" 2>/dev/null | sed -n 's/.*HD(\([0-9][0-9]*\),GPT,.*/\1/p')"
  sz="$(/usr/sbin/nvram "${BOOT_PATH}" 2>/dev/null | sed -n 's/.*HD([0-9][0-9]*,GPT,[^,]*,[^,]*,\(0x[0-9A-Fa-f][0-9A-Fa-f]*\)).*/\1/p')"
  s=""
  if [ -n "${sz}" ] ; then
    s=$(( sz * 512 ))
  fi
  n="$(/usr/sbin/ioreg -r -c IOMedia -l 2>/dev/null | /usr/bin/awk -v U="${1}" -v P="${p}" -v S="${s}" '
    function hit() { return bsd != "" && (uu == U || (uu == "" && P != "" && S != "" && pid == P && sz == S)) }
    /\+-o / { if (hit()) { print bsd; found = 1; exit } uu = ""; bsd = ""; pid = ""; sz = "" }
    /"UUID" = "/ { x = $0; sub(/.*"UUID" = "/, "", x); sub(/".*/, "", x); uu = x }
    /"BSD Name" = "/ { x = $0; sub(/.*"BSD Name" = "/, "", x); sub(/".*/, "", x); bsd = x }
    /"Partition ID" = / { x = $0; sub(/.*"Partition ID" = /, "", x); pid = x + 0 }
    /"Size" = / { x = $0; sub(/.*"Size" = /, "", x); sz = x }
    END { if (!found && hit()) print bsd }')"
  if [ -n "${n}" ] ; then
    echo "/dev/${n}"
  fi
}

# Acer 5920G: OpenCore's own nvramdump is a 10.6+ binary (LC_DYLD_INFO_ONLY, refused by the 10.4 / 10.5 dyld);
# nvramdump32 (i386, classic Mach-O, same output) is used there. Prints the file name to use from this folder.
dumpBinaryName() {
  if [ "$(getDarwinMajorVersion)" -lt 10 ] && [ -f ./nvramdump32 ] ; then
    echo nvramdump32
  else
    echo nvramdump
  fi
}

# Save some diskutil info in emulated NVRAM for use at daemon shutdown:
#  - While we can access diskutil normally at agent startup and at logout hook;
#  - We cannot use diskutil at daemon shutdown, because:
#     "Unable to run because unable to use the DiskManagement framework.
#     Common reasons include, but are not limited to, the DiskArbitration
#     framework being unavailable due to being booted in single-user mode."
#  - At daemon startup, diskutil works but the device may not be ready
#    immediately, but macOS restarts us quickly (~5s) and then we can run.
# Note that saving any info for use at process shutdown if not running as
# daemon (sudo) would have to go into e.g. a file not nvram.
#
# $1 = 0 - Set node var, but do not save in emulated NVRAM
# $1 = 1 - Set node var and save in emulated NVRAM
#
saveMount() {
  UUID="$(/usr/sbin/nvram "${BOOT_PATH}" | sed 's/.*GPT,\([^,]*\),.*/\1/')"
  if [ "$(printf '%s' "${UUID}" | /usr/bin/wc -c)" -eq 36 ] && [ -z "$(echo "${UUID}" | sed 's/[-0-9A-F]//g')" ] ; then
    node="$(nodeForUUID "${UUID}")"

    # This may randomly fail initially, if so the script gets restarted by
    # launchd and eventually succeeds.
    if [ "${node}" = "" ] ; then
      abort "Cannot access device node!"
    fi

    doLog "Found boot device at ${node}"

    if [ "${1}" = "1" ] ; then
      # Acer 5920G (2 Dec 2026, FIX-LIST A15: NVRAM not saved at shutdown on 10.11, "Failed to mount!"): at shutdown
      # kextd is gone, so a FAT mount only works if msdosfs is already in the kernel. Load it now, while it still can be.
      /usr/sbin/kextstat -b com.apple.filesystems.msdosfs 2>/dev/null | grep -q com.apple.filesystems.msdosfs ||
        sudo /sbin/kextload /System/Library/Extensions/msdosfs.kext 1>/dev/null 2>&1 ||
        doLog "WARNING: msdosfs not loaded now; the shutdown mount may fail"
      if [ "$BOTH" = "1" ] &&
         [ "$DAEMON" = "1" ]; then
        doLog "Using both agent and daemon, delaying early mount"
      else
        earlyMount
      fi

      # Use hopefully emulated NVRAM as temporary storage for the boot
      # device node discovered with diskutil.
      # If we are in emulated NVRAM, should not appear at next boot as
      # nvramdump does not write values from OC GUID back to nvram.plist.
      sudo /usr/sbin/nvram "${BOOT_NODE}=${node}" || abort "Failed to store boot device!"
    fi
  else
    abort "Missing or invalid ${BOOT_PATH} value!"
  fi
}

# Acer 5920G (21 Nov 2026 log: started from the installer stick, the stick taken out, then Install Extras: "Cannot
# access device node!" - and since install uninstalls first, the hook that had worked was gone). Returns 0 when
# OpenCore's boot device is here, 1 when boot-path is valid but that partition is not attached now, 2 when there is
# no valid boot-path (not started by OpenCore).
bootDeviceHere() {
  local u n i
  u="$(/usr/sbin/nvram "${BOOT_PATH}" 2>/dev/null | sed 's/.*GPT,\([^,]*\),.*/\1/')"
  if [ "$(printf '%s' "${u}" | /usr/bin/wc -c)" -eq 36 ] && [ -z "$(echo "${u}" | sed 's/[-0-9A-F]//g')" ] ; then
    for i in 1 2 3 ; do
      n="$(nodeForUUID "${u}")"
      [ -n "${n}" ] && return 0
      sleep 1
    done
    return 1
  fi
  return 2
}

# $1 = 0 - Use existing node var, do not fetch from emulated NVRAM
# $1 = 1 - Use node var saved in emulated NVRAM
#
# $2 = 0 - Just touch nvram.plist
# $2 = 1 - Really save NVRAM state to nvram.plist
# $2 = 2 - Just pre-mount
#
saveNvram() {
  if [ "${1}" = "1" ] ; then
    # . matches tab, note that \t for tab cannot be used in earlier macOS (e.g Mojave)
    node=$(/usr/sbin/nvram "$BOOT_NODE" | sed -n "s/${BOOT_NODE}.//p")
    if [ "$2" = "1" ]; then
      if [ ! "$INSTALLED" = "1" ] ; then
        # don't trash saved value if daemon or agent is live
        launchctl print "$DAEMON_ID" 2>/dev/null 1>/dev/null || \
        launchctl print "$AGENT_ID" 2>/dev/null 1>/dev/null || \
        sudo /usr/sbin/nvram -d "$BOOT_NODE"
      else
        sudo /usr/sbin/nvram -d "$BOOT_NODE"
      fi
    fi
  fi

  if [ "${node}" = "" ] ; then
    abort "Cannot access saved device node!"
  elif [ "${node}" = "null" ] ; then
    if [ ! "$AGENT" = "1" ] ; then
      sudo /usr/sbin/nvram "${BOOT_NODE}=" || abort "Failed to remove boot node variable!"
    fi
    doLog "Uninstalling…"
    return
  fi

  if [ "$INSTALLED" = "1" ] &&
     [ "$AGENT"     = "1" ] ; then
    if /usr/sbin/nvram "${DAEMON_WAITING}" 1>/dev/null 2>/dev/null ; then
      echo -n
    else
      doLog "Daemon is not waiting, stopping..."
      return
    fi
  fi

  mount_path=$(mount | sed -n "s:${node} on \(.*\) (.*$:\1:p")
  if [ ! "${mount_path}" = "" ] ; then
    doLog "Found mounted at ${mount_path}"
    if [ "$DAEMON" = "1" ] &&
       [ "$BOTH" = "1" ] &&
       [ ! "$2"  = "2" ] &&
       [ "$(getDarwinMajorVersion)" -ge ${LAUNCHD_BOTH} ] ; then
       doLog "WARNING: User-mounted ESP may not save NVRAM successfully"
    fi
  else
    if [ "$INSTALLED" = "1" ] &&
       [ "$AGENT"     = "1" ] ; then
      # This should have been pre-mounted for us by daemon
      abort "Agent cannot mount ESP!"
    fi
    # use reasonably assumed unique path
    mount_path="/Volumes/${UNIQUE_DIR}"
    sudo mkdir -p "${mount_path}" || abort "Failed to make directory!"
    # Acer 5920G (21 Nov 2026 logs): since the ESP holds OpenCore's Debug logs Spotlight builds a store on every mount
    # and holds the volume: "Saved nvram.plist" -> "Unmounted with diskutil" took 10 s, at every logout / restart /
    # shutdown. nobrowse: not shown in Finder and never indexed. (Plain mount again if this mount refuses the option.)
    # 1529f (27 Nov 11:47 log: "mount_msdos: /dev/disk0s1: Resource busy" once at start-up, while something else had
    # the ESP for a moment): two more tries, 3 s apart, before giving up.
    sudo mount -t msdos -o nobrowse "${node}" "${mount_path}" 2>/dev/null || sudo mount -t msdos "${node}" "${mount_path}" 2>/dev/null ||
      { sleep 3; sudo mount -t msdos -o nobrowse "${node}" "${mount_path}" 2>/dev/null; } ||
      { sleep 3; sudo mount -t msdos "${node}" "${mount_path}"; } || abort "Failed to mount!"
    doLog "Mounted at ${mount_path}"
    MOUNTED=1
  fi

  if [ "${NVRAM_DIR}" = "" ] ; then
    nvram_dir="${mount_path}"
  else
    nvram_dir="${mount_path}/${NVRAM_DIR}"
    if [ ! -d "${nvram_dir}" ] ; then
      mkdir "${nvram_dir}" || abort "Failed to make directory ${nvram_dir}"
    fi
  fi

  if [ "${2}" = "2" ] ; then
    doLog "Killing agent…"
    sudo /usr/sbin/nvram "${DAEMON_WAITING}=1" || abort "Failed to set daemon-waiting variable!"
    kill "$3" || abort "Cannot kill agent!"
    if [ "$BOTH" = "1" ] ; then
      sleep 1 & wait
      sudo /usr/sbin/nvram "${DAEMON_WAITING}=" || abort "Failed to remove daemon-waiting variable!"
    fi
  elif [ ! "${2}" = "1" ] ; then
    # Just touch nvram.plist
    touch "${nvram_dir}/nvram.plist" || abort "Failed to touch nvram.plist!"
    doLog "Touched nvram.plist"
  else
    # Really save NVRAM
    rm -f /tmp/nvram.plist
    if [ ! "$INSTALLED" = "1" ] && xattr -p com.apple.quarantine "${USE_NVRAMDUMP}" >/dev/null 2>&1 ; then
      # Acer (X2): macOS 10.15+ refuses a downloaded nvramdump, and the flag cannot be removed on the read-only
      # image: a private copy without the flag saves this time
      DUMPDIR="$(mktemp -d /tmp/nvramdump.XXXXXX)" || abort "Failed to make a temporary folder!"
      DUMPOK=0
      cp "${USE_NVRAMDUMP}" "${DUMPDIR}/nvramdump" && chmod 755 "${DUMPDIR}/nvramdump" &&
        { xattr -d com.apple.quarantine "${DUMPDIR}/nvramdump" 2>/dev/null ; "${DUMPDIR}/nvramdump" ; } && DUMPOK=1
      rm -rf "${DUMPDIR}"
      [ "$DUMPOK" = "1" ] || abort "failed to save nvram.plist!"
    else
      ${USE_NVRAMDUMP} || abort "failed to save nvram.plist!"
    fi

    if [ -f "${nvram_dir}/nvram.plist" ] ; then
      cp "${nvram_dir}/nvram.plist" "${nvram_dir}/nvram.fallback" || abort "Failed to create nvram.fallback!"
      doLog "Copied nvram.fallback"
    fi

    cp /tmp/nvram.plist "${nvram_dir}/nvram.plist" || abort "Failed to copy nvram.plist!"
    doLog "Saved nvram.plist"

    rm -f /tmp/nvram.plist

    if [ -f "${nvram_dir}/nvram.used" ] ; then
      rm "${nvram_dir}/nvram.used" || abort "Failed to delete nvram.used!"
      doLog "Deleted nvram.used"
    fi
  fi

  # We would like to always unmount here if we made the mount point, but at exit of
  # installed daemon umount fails with "Resource busy" and diskutil is not available.
  # This should not cause any problem except that the boot drive will be left mounted
  # at the unique path if the daemon process gets killed (the process would then be
  # restarted by macOS and NVRAM should still be saved at exit).
  while [ "$MOUNTED" = "1" ] ;
  do
    # For logout hook or if running in immediate mode, we can clean up.
    if [   "$LOGOUT"    = "1" ] ||
       [ ! "$INSTALLED" = "1" ] ||
       [ "$2" = "2" ] ; then
      # Sometimes needed after directory access...
      # # if [ ! "$2" = "2" ] ; then
      # #   sleep 1 & wait
      # # fi

      # Depending on how installed and macOS version, either unmount may be needed.
      # (On Lion failure of 'diskutil unmount' may be to say volume is already unmounted when it is not.)
      MOUNTED=0
      sudo diskutil unmount "${node}" 1>/dev/null 2>/dev/null || MOUNTED=1

      if [ "$MOUNTED" = "0" ] ; then
        doLog "Unmounted with diskutil"
      else
        sudo umount "${node}" && MOUNTED=0
        if [ "$MOUNTED" = "0" ] ; then
          sudo rmdir "${mount_path}" || abort "Failed to remove directory!"
          doLog "Unmounted with umount"
        else
          if [ "$INSTALLED" = "1" ] ; then
            abort "Failed to unmount!"
          else
            doLog "Retrying…"
          fi
        fi
      fi
    fi
  done
}

onComplete() {
  doLog "Trap ${1}"

  if [ "$DAEMON" = "1" ] ; then
    saveNvram 1 1
  elif [ "$AGENT" = "1" ] ; then
    saveNvram 1 0
  fi

  doLog "Ended."

  # Required if running directly (launchd kills any orphaned child processes by default).
  # ShellCheck ref: https://github.com/koalaman/shellcheck/issues/648#issuecomment-208306771
  # shellcheck disable=SC2046
  kill $(jobs -p)

  exit 0
}

if [ ! -x /usr/bin/dirname   ] ||
   [ ! -x /usr/bin/basename  ] ||
   [ ! -x /usr/bin/wc        ] ||
   [ ! -x /usr/sbin/diskutil ] ||
   [ ! -x /usr/sbin/nvram    ] ; then
  earlyAbort "Unix environment is broken!"
fi

NVRAM_DIR="NVRAM"

OCNVRAMGUID="4D1FDA02-38C7-4A6A-9CC6-4BCCA8B30102"

# Darwin version from which we can wake a sleeping daemon, corresponds to Yosemite and upwards.
LAUNCHD_DARWIN=14

# Darwin version for which we need both agent and daemon, corresponds to Sonoma and upwards.
LAUNCHD_BOTH=23

# OC generated NVRAM var
BOOT_PATH="${OCNVRAMGUID}:boot-path"

# temp storage vars for this script
BOOT_NODE="${OCNVRAMGUID}:boot-node"
DAEMON_WAITING="${OCNVRAMGUID}:daemon-waiting"

# re-use as unique directory name for mount point when needed
UNIQUE_DIR="${BOOT_NODE}"

PRIVILEGED_HELPER_TOOLS="/Library/PrivilegedHelperTools"

ORG="org.acidanthera.nvramhook"
NVRAMDUMP="${PRIVILEGED_HELPER_TOOLS}/${ORG}.nvramdump.helper"

DAEMON_ID="system/${ORG}.daemon"
DAEMON_PLIST="/Library/LaunchDaemons/${ORG}.daemon.plist"
DAEMON_PARAMS="daemon"

# 1529g: the user at the console, not always 501 (the first account); 501 when nobody is logged in
AGENT_UID=$(stat -f %u /dev/console 2>/dev/null)
case "${AGENT_UID}" in ''|0|*[!0-9]*) AGENT_UID=501 ;; esac
AGENT_ID="gui/${AGENT_UID}/${ORG}.agent"
AGENT_PLIST="/Library/LaunchAgents/${ORG}.agent.plist"
AGENT_PARAMS="agent"

HELPER="${PRIVILEGED_HELPER_TOOLS}/${ORG}.helper"
LAUNCHFILE_DAEMON="${PRIVILEGED_HELPER_TOOLS}/${ORG} System Daemon"
LAUNCHFILE_AGENT="${PRIVILEGED_HELPER_TOOLS}/${ORG} User Agent"

LOGDIR="/var/log/${ORG}.launchd"
# launchd .plist configuration is set in install() to redirect stdout and stderr (useful) to LOGFILE anyway.
LOGFILE="${LOGDIR}/launchd.log"

SELFDIR="$(/usr/bin/dirname "${0}")"
SELFNAME="$(/usr/bin/basename "${0}")"

# -R sets this, on newer macOS only; date format is required because root from user sudo and root
# when running daemons or logout hooks are picking up different date formats.
DATEFORMAT="%a, %d %b %Y %T %z"

# Detect whether we're running renamed, i.e. installed copy, or else presumably from distribution directory.
if [ ! "$SELFNAME" = "Launchd.command" ] ; then
  USE_NVRAMDUMP="${NVRAMDUMP}"
  INSTALLED=1
else
  cd "${SELFDIR}" || earlyAbort "Failed to enter working directory!"

  if [ ! -f "./$(dumpBinaryName)" ] ; then
    earlyAbort "Compiled nvramdump is not found!"
  fi
  chmod 755 "./$(dumpBinaryName)" 2>/dev/null

  USE_NVRAMDUMP="./$(dumpBinaryName)"
fi

for arg;
do
  case $arg in
    install )
      INSTALL=1
      ;;
    uninstall )
      UNINSTALL=1
      ;;
    daemon )
      DAEMON=1
      ;;
    "daemon both" )
      DAEMON=1
      BOTH=1
      ;;
    agent )
      AGENT=1
      ;;
    "agent both" )
      AGENT=1
      BOTH=1
      ;;
    both )
      BOTH=1
      ;;
    logout )
      LOGOUT=1
      ;;
    status )
      STATUS=1
      ;;
    # Usage for invalid param.
    # Note script called as logout hook gets passed name of user logging out as a param.
    * )
      if [ ! "$INSTALLED" = "1" ] ; then
        usage
        exit 0
      fi
      ;;
  esac
done

# Get root permissions early if immediate mode.
if [ "$INSTALL"   = "1" ] ||
   [ "$UNINSTALL" = "1" ] ||
   [ "$STATUS"    = "1" ] ; then
  # Acer 5920G (AspireSMC 2.8): Install Acer EFI.app runs the extras as root (one password); every step here uses
  # sudo anyway, so as root they run the same. LAUNCHD_ALLOW_ROOT=1 is set only by Extras/install-acer-extras.command.
  if [ "$(whoami)" = "root" ] && [ -z "$LAUNCHD_ALLOW_ROOT" ] ; then
    earlyAbort "Do not run this script as root!"
  fi

  sudo echo -n || earlyAbort "Could not obtain sudo!"

  if [ "$INSTALL" = "1" ] ; then
    UNINSTALL=1
  fi

  if [ "$UNINSTALL" = "1" ] ||
     [ "$STATUS"    = "1" ] ; then
    # For agent/daemon pid prefer 'launchctl list' as it works on older macOS where 'launchtl print' does not.
    DAEMON_PID="$(sudo launchctl list | sed -n "s/\([0-9\-]*\).*${ORG}.daemon/\1/p" | sed 's/-/Failed to start!/')"
    AGENT_PID="$(launchctl list | sed -n "s/\([0-9\-]*\).*${ORG}.agent/\1/p" | sed 's/-/Failed to start!/')"
    LOGOUT_HOOK="$(sudo defaults read com.apple.loginwindow LogoutHook 2>/dev/null)"
  fi
fi

# If not told what to do, work it out.
# When running as daemon, 'daemon' is specified as a param.
if [ ! "$DAEMON" = "1" ] &&
   [ ! "$AGENT"  = "1" ] &&
   [ ! "$BOTH"   = "1" ] &&
   [ ! "$LOGOUT" = "1" ] ; then
  if [ "$INSTALL"   = "1" ] ||
     [ "$UNINSTALL" = "1" ] ; then
    # When not specified, choose to (un)install daemon or logout hook depending on macOS version.
    if [ "$(getDarwinMajorVersion)" -ge ${LAUNCHD_BOTH} ] ; then
      echo "Darwin $(uname -r) >= ${LAUNCHD_BOTH}, using both agent and daemon"
      BOTH=1
      AGENT=1
      DAEMON=1
    elif [ "$(getDarwinMajorVersion)" -ge ${LAUNCHD_DARWIN} ] ; then
      echo "Darwin $(uname -r) >= ${LAUNCHD_DARWIN}, using daemon"
      DAEMON=1
    else
      echo "Darwin $(uname -r) < ${LAUNCHD_DARWIN}, using logout hook."
      LOGOUT=1
    fi
  else
    if [ "$INSTALLED" = "1" ] ; then
      # If installed with no type as a param, we are installed as logout hook.
      LOGOUT=1
    elif [ ! "$STATUS" = "1" ] ; then
      # Usage for no params.
      usage
      exit 0
    fi
  fi
fi

if [ ! "$INSTALLED" = "1" ] &&
   [ "$BOTH" = "1" ] ; then
  LOG_PREFIX="Both"
  AGENT=1
  DAEMON=1
  AGENT_PARAMS="${AGENT_PARAMS} both"
  DAEMON_PARAMS="${DAEMON_PARAMS} both"
elif [ "$DAEMON" = "1" ] ; then
  LOG_PREFIX="Daemon"
elif [ "$AGENT" = "1" ] ; then
  LOG_PREFIX="Agent"
elif [ "$LOGOUT" = "1" ] ; then
  LOG_PREFIX="Logout"
fi

if [ ! "$INSTALLED" = "1" ] ; then
  LOG_PREFIX="${LOG_PREFIX}-Immediate"
fi

if [   "$INSTALL" = "1" ] &&
   [   "$AGENT"   = "1" ] &&
   [ ! "$DAEMON"  = "1" ] ; then
  earlyAbort "Standalone agent install is not supported!"
fi

if [ "$UNINSTALL" = "1" ] ; then
  msg="$(uninstall)"
  if [ ! "${msg}" = "" ] ; then
    doLog "${msg}"
  fi
  if [ ! "$INSTALL" = "1" ] ; then
    exit 0
  fi
fi

if [ "$INSTALL" = "1" ] ; then
  installLog

  # Save NVRAM immediately, this will become the fallback NVRAM after the first shutdown.
  # Do not install if this fails, since this indicates that required boot path from OC is
  # not available, or other fatal error.
  if [ "$DAEMON" = "1" ] ||
     [ "$LOGOUT" = "1" ] ; then
    doLog "Installing…"
    bootDeviceHere
    if [ $? -eq 1 ] ; then
      # Acer 5920G: OpenCore started from a disk that is gone now (a USB stick taken out after start-up); the hook is
      # installed all the same and saves from the next shutdown that follows a start from a disk that is here
      doLog "OpenCore started from a disk that is not attached now (USB stick taken out?): installed without the initial save"
    else
      doLog "Saving initial nvram.plist…"
      saveMount 0
      if [ "$DAEMON" = "1" ] ; then
        # daemon
        saveNvram 0 1
      else
        # logout hook
        saveNvram 0 1
      fi
    fi
  fi

  install

  exit 0
fi

if [ "$STATUS" = "1" ] ; then
  status
  exit 0
fi

if [ "${LOGOUT}" = "1" ] ; then
  saveMount 0
  saveNvram 0 1
  exit 0
fi

# Useful for trapping all signals to see what we get.
#for s in {1..31} ;do trap "onComplete $s" $s ;done

# Trap CTRL+C for testing for immediate mode, and trap normal or forced daemon
# or agent termination. Separate trap commands so we can log which was caught.
trap "onComplete SIGINT" SIGINT
trap "onComplete SIGTERM" SIGTERM

doLog "Starting…"

if [ "$DAEMON" = "1" ] ; then
  saveMount 1
fi

if [ "$DAEMON" = "1" ] &&
   [ "$BOTH"   = "1" ] ; then
  agent_pid=""
  doLog "Waiting for agent…"
  while [ "$agent_pid" = "" ] ;
  do
    agent_pid="$(pgrep -f "$(echo "${HELPER} agent" | sed "s/\./\\\./g")")"
    if [ "$agent_pid" = "" ] ; then
     # https://apple.stackexchange.com/a/126066/113758
     # Only works from Yosemite upwards.
     sleep 5 & wait
    fi
  done
  doLog "Found agent…"
  saveNvram 1 2 "$agent_pid"
fi

while true
do
  doLog "Running…"

  # https://apple.stackexchange.com/a/126066/113758
  # Only works from Yosemite upwards.
  sleep $RANDOM & wait
done
