#!/system/bin/sh
# Turn a rooted Android phone into a USB boot keyboard (works in PC BIOS too).
# Needs a kernel with CONFIG_USB_CONFIGFS_F_HID=y. Run as root.
#
#   sh kb.sh setup      add the keyboard to the phone's USB (re-run after re-plugging)
#   sh kb.sh solo       keyboard ONLY: hides file transfer/ADB so an old BIOS sees just a keyboard
#   sh kb.sh status     show whether the PC has connected to the keyboard
#   sh kb.sh            interactive: type key names (f1, enter, esc, up ...), q to quit
#   sh kb.sh f1         press one key and exit
#   sh kb.sh remove     take the keyboard out again (or just reboot the phone)

G=/config/usb_gadget/g1
F=$G/functions/hid.kbd
C=$(ls -d $G/configs/* 2>/dev/null | head -n1)
DEV=/dev/hidg0
SAVED=/data/local/tmp/kb_saved_links
SAVED_ATTRS=/data/local/tmp/kb_saved_attrs
# USB IDs used in solo mode, so Windows doesn't reuse the phone's MTP/ADB driver
SOLO_VID=0x1d6b   # Linux Foundation
SOLO_PID=0x0104   # generic gadget

# Standard boot keyboard report descriptor (63 bytes), as octal escapes
DESC='\005\001\011\006\241\001\005\007\031\340\051\347\025\000\045\001\165\001\225\010\201\002\225\001\165\010\201\003\225\005\165\001\005\010\031\001\051\005\221\002\225\001\165\003\221\003\225\006\165\010\025\000\045\145\005\007\031\000\051\145\201\000\300'

udc_name() {
  u=$(cat $G/UDC 2>/dev/null)
  [ -z "$u" ] && u=$(ls /sys/class/udc 2>/dev/null | head -n1)
  echo "$u"
}

setup() {
  MODE=$1
  if [ "$(id -u)" != "0" ]; then echo "Run as root (type su first)"; exit 1; fi
  if [ ! -d $G ]; then echo "No USB gadget at $G"; exit 1; fi
  UDC=$(udc_name)
  echo "" > $G/UDC 2>/dev/null           # unbind so settings can be changed
  rm -f $C/hid.kbd                        # unlink so its settings aren't "busy"
  mkdir -p $F 2>/dev/null
  if [ ! -e $F/report_desc ]; then echo "Kernel refused to create the HID function"; echo $UDC > $G/UDC; exit 1; fi
  echo 1 > $F/protocol                    # 1 = keyboard
  echo 1 > $F/subclass                    # 1 = boot device (needed by BIOS)
  echo 8 > $F/report_length
  printf "$DESC" > $F/report_desc
  if [ "$MODE" = "solo" ]; then
    # remember and unlink the phone's other USB functions (MTP, ADB, ...)
    [ -e $SAVED ] || : > $SAVED
    for l in $C/*; do
      [ -L "$l" ] || continue
      n=$(basename "$l")
      [ "$n" = "hid.kbd" ] && continue
      echo "$n $(readlink "$l")" >> $SAVED
      rm "$l"
    done
    # new device identity + no Microsoft OS descriptors, so Windows loads the plain keyboard driver
    if [ ! -e $SAVED_ATTRS ]; then
      for a in idVendor idProduct bcdDevice bDeviceClass bDeviceSubClass bDeviceProtocol; do
        echo "$a $(cat $G/$a)" >> $SAVED_ATTRS
      done
      [ -e $G/os_desc/use ] && echo "os_desc/use $(cat $G/os_desc/use)" >> $SAVED_ATTRS
    fi
    echo $SOLO_VID > $G/idVendor
    echo $SOLO_PID > $G/idProduct
    echo 0x0100 > $G/bcdDevice
    echo 0 > $G/bDeviceClass
    echo 0 > $G/bDeviceSubClass
    echo 0 > $G/bDeviceProtocol
    [ -e $G/os_desc/use ] && echo 0 > $G/os_desc/use
  fi
  [ -e $C/hid.kbd ] || ln -s $F $C/hid.kbd
  echo $UDC > $G/UDC
  sleep 1
  if [ -e $DEV ]; then
    chmod 666 $DEV
    echo "OK: phone is now a USB keyboard ($DEV)"
    sleep 1
    status
  else
    echo "Function added but $DEV did not appear. Unplug/replug the cable and run setup again."
  fi
}

remove() {
  UDC=$(udc_name)
  echo "" > $G/UDC 2>/dev/null
  rm -f $C/hid.kbd
  rmdir $F 2>/dev/null
  if [ -e $SAVED ]; then
    while read n t; do [ -e "$C/$n" ] || ln -s "$t" "$C/$n"; done < $SAVED
    rm -f $SAVED
  fi
  if [ -e $SAVED_ATTRS ]; then
    while read a v; do echo "$v" > "$G/$a"; done < $SAVED_ATTRS
    rm -f $SAVED_ATTRS
  fi
  echo $UDC > $G/UDC
  echo "Keyboard removed"
}

usb_state() { cat /sys/class/udc/$(udc_name)/state 2>/dev/null; }

status() {
  st=$(usb_state)
  echo "USB state: ${st:-unknown}"
  echo "Functions active: $(for l in $C/*; do [ -L "$l" ] && basename $(readlink "$l"); done | tr '\n' ' ')"
  case "$st" in
    configured) echo "-> A PC is connected. If keys still fail, the PC ignored the keyboard part: try 'sh kb.sh solo'." ;;
    "not attached") echo "-> No PC detected: plug the cable into a PC that is switched on (and use a data cable, not charge-only)." ;;
    suspended) echo "-> PC is asleep or off. It wakes up when the PC is on." ;;
    addressed) echo "-> The PC saw the device but didn't activate it. Run 'sh kb.sh solo', then unplug and replug the cable." ;;
    *) echo "-> PC is still connecting (or the cable is charge-only). Wait a few seconds and run status again." ;;
  esac
}

# HID usage codes in 3-digit octal
code() {
  case "$1" in
    f1) echo 072;; f2) echo 073;; f3) echo 074;; f4) echo 075;; f5) echo 076;; f6) echo 077;;
    f7) echo 100;; f8) echo 101;; f9) echo 102;; f10) echo 103;; f11) echo 104;; f12) echo 105;;
    enter) echo 050;; esc) echo 051;; bksp|backspace) echo 052;; tab) echo 053;; space) echo 054;;
    del|delete) echo 114;; ins|insert) echo 111;; home) echo 112;; end) echo 115;;
    pgup) echo 113;; pgdn) echo 116;;
    right) echo 117;; left) echo 120;; down) echo 121;; up) echo 122;;
    y) echo 034;; n) echo 021;;
    *) echo "";;
  esac
}

press() {
  c=$(code "$1")
  if [ -z "$c" ]; then echo "unknown key: $1"; return 1; fi
  if [ ! -e $DEV ]; then echo "$DEV missing: run 'sh kb.sh setup' first"; return 1; fi
  if [ "$(usb_state)" != "configured" ]; then echo "Not sent: no PC is using the keyboard yet."; status; return 1; fi
  if printf "\\000\\000\\${c}\\000\\000\\000\\000\\000" > $DEV 2>/dev/null; then
    sleep 0.05
    printf '\000\000\000\000\000\000\000\000' > $DEV
    echo "pressed $1"
  else
    echo "FAILED to send $1: the PC connected but isn't using the keyboard part. Try: sh kb.sh solo"
    return 1
  fi
}

case "$1" in
  setup) setup ;;
  solo) setup solo ;;
  status) status ;;
  remove) remove ;;
  "")
    echo "Keys: f1-f12 enter esc del ins home end pgup pgdn up down left right tab space bksp y n  (q = quit)"
    while printf 'key> ' && read k; do
      [ "$k" = "q" ] && break
      [ -n "$k" ] && press "$k"
    done ;;
  *) for k in "$@"; do press "$k"; done ;;
esac
