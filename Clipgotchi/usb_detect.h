// usb_detect.h: is the USB port talking to a computer?
// Kept out of Clipgotchi.ino on purpose: the Arduino IDE scans .ino files for
// functions to declare and mangles templates like these, but leaves .h alone.
#pragma once
#include <Arduino.h>

namespace usbdetect {
  // Used when Serial has isConnected() (USB CDC On Boot: Enabled)
  template <class T> auto impl(T& port, int) -> decltype(port.isConnected(), bool()) { return port.isConnected(); }
  // Used otherwise: the core can't tell, so say no
  template <class T> bool impl(T&, long) { return false; }
}

inline bool usbHostConnected() { return usbdetect::impl(Serial, 0); }
