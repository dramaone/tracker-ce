#pragma once

#include "OctaMedPattern.h"

// Owns the lifecycle of one translated OctaMED pattern while borrowing both
// the compact source model and the full-size playback buffer from its caller.
// The playback buffer must remain valid until release() succeeds.
class OctaMedPlaybackOwner
{
  public:
    bool prepare(Sequencer& sequencer,
                 const OctaMedPattern& source,
                 Sequencer::strPattern& playbackBuffer);

    bool start(uint8_t fromRow = 0);
    bool stop();
    bool release();

    bool isPrepared() const { return sequencer != nullptr && playbackBuffer != nullptr; }

  private:
    Sequencer* sequencer = nullptr;
    Sequencer::strPattern* playbackBuffer = nullptr;
};
