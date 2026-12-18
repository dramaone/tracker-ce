#include "mtMidi.h"

void midiInit(UartMidi*, UsbMidi*) {}
void midiUpdate() {}
void handleJackNoteOn(byte, byte, byte) {}
void handleJackNoteOff(byte, byte, byte) {}
void handleUsbNoteOn(byte, byte, byte) {}
void handleUsbNoteOff(byte, byte, byte) {}
void midiSetAudioBlockStartUs(uint32_t) {}
void midiSetClockSubBlockOffsetUs(uint32_t) {}
void sendMidiStart() {}
void sendMidiClock() {}
void sendMidiStop() {}
void receiveUsbRealtime(uint8_t) {}
void receiveUsbStart() {}
void receiveUsbStop() {}
void receiveJackStart() {}
void receiveJackStop() {}
void receiveJackContinue() {}
void receiveJackClock() {}
void handleUsbSongPosition(uint16_t) {}
void handleJackSongPosition(unsigned int) {}
void handleJackControlChange(byte, byte, byte) {}
void handleUSBControlChange(byte, byte, byte) {}
void receiveClock() {}
void receiveStart() {}
void receiveContinue() {}
void receiveStop() {}
void sendCC(uint8_t, uint8_t, uint8_t, bool) {}
void sendProgramChange(uint8_t, uint8_t, bool) {}
void sendAfterTouch(uint8_t, uint8_t, bool) {}
void sendPolyPressure(uint8_t, uint8_t, uint8_t, bool) {}
void sendPitchbend(int16_t, int8_t, bool) {}
void sendMidiNoteOn(uint8_t, uint8_t, uint8_t, bool) {}
void sendMidiNoteOff(uint8_t, uint8_t, uint8_t, bool) {}
void resetMidi() {}
void setHandleNoteOnAction(void (*)(uint8_t, uint8_t, uint8_t)) {}
void sendNoteOnRaw(uint8_t, uint8_t, uint8_t) {}
