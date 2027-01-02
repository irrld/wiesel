//
//   Copyright 2026 Metehan Gezer
//
//    Licensed under the Apache License, Version 2.0 (the "License");
//    you may not use this file except in compliance with the License.
//    You may obtain a copy of the License at
//
//        http://www.apache.org/licenses/LICENSE-2.0
//

#import <CoreHaptics/CoreHaptics.h>
#import <dispatch/dispatch.h>

#include <vector>

#include "window/w_haptics.h"

// All of it happens on a queue of its own, as the system can take its time to
// answer and no frame should wait for it.
@interface WieselHaptics : NSObject
- (void)run;
- (void)rest;
- (void)play:(CHHapticPattern*)pattern;
- (void)stop;
@end

@implementation WieselHaptics {
  dispatch_queue_t _queue;
  CHHapticEngine* _engine;
  id<CHHapticPatternPlayer> _player;
  BOOL _running;
}

- (instancetype)init {
  if ((self = [super init])) {
    _queue = dispatch_queue_create(
        "wiesel.haptics",
        dispatch_queue_attr_make_with_qos_class(
            DISPATCH_QUEUE_SERIAL, QOS_CLASS_USER_INTERACTIVE, 0));
  }
  return self;
}

// Starting takes longer than a tap may be late, so it stays started.
- (void)run {
  dispatch_async(_queue, ^{
    [self startEngine];
  });
}

- (void)rest {
  dispatch_async(_queue, ^{
    self->_player = nil;
    self->_running = NO;
    [self->_engine stopWithCompletionHandler:nil];
  });
}

- (void)play:(CHHapticPattern*)pattern {
  dispatch_async(_queue, ^{
    if (![self startEngine]) {
      return;
    }
    id<CHHapticPatternPlayer> player =
        [self->_engine createPlayerWithPattern:pattern error:nil];
    [self->_player stopAtTime:CHHapticTimeImmediate error:nil];
    self->_player = player;
    if (![player startAtTime:CHHapticTimeImmediate error:nil]) {
      // Gone without a word. The next one starts it again.
      self->_running = NO;
    }
  });
}

- (void)stop {
  dispatch_async(_queue, ^{
    [self->_player stopAtTime:CHHapticTimeImmediate error:nil];
    self->_player = nil;
  });
}

- (BOOL)startEngine {
  if (!_engine) {
    _engine = [[CHHapticEngine alloc] initAndReturnError:nil];
    // Otherwise it takes part in our sound.
    _engine.playsHapticsOnly = YES;
    __weak WieselHaptics* weak = self;
    _engine.stoppedHandler = ^(CHHapticEngineStoppedReason reason) {
      [weak forgetPlayer];
    };
    _engine.resetHandler = ^{
      [weak forgetPlayer];
      [weak run];
    };
  }
  if (!_running) {
    _running = [_engine startAndReturnError:nil];
  }
  return _running;
}

- (void)forgetPlayer {
  dispatch_async(_queue, ^{
    self->_player = nil;
    self->_running = NO;
  });
}
@end

namespace wiesel {

// Null on an iPad, which has nothing to vibrate with.
static WieselHaptics* Haptics() {
  static WieselHaptics* haptics =
      CHHapticEngine.capabilitiesForHardware.supportsHaptics
          ? [[WieselHaptics alloc] init]
          : nil;
  return haptics;
}

bool HasHapticsIos() {
  return Haptics() != nil;
}

// While the app is in front.
void KeepHapticsReadyIos(bool ready) {
  if (ready) {
    [Haptics() run];
  } else {
    [Haptics() rest];
  }
}

static CHHapticEventParameter* MakeParameter(CHHapticEventParameterID name,
                                             float value) {
  return [[CHHapticEventParameter alloc] initWithParameterID:name value:value];
}

// TOCHECK: nobody has felt it yet, nor how long kRelease lasts.
CHHapticPattern* MakePatternIos(const std::vector<HapticEvent>& pattern) {
  // Lets go slowly where the next event may already begin. From 0 to 1, in no
  // unit Apple tells.
  constexpr float kRelease = 0.3f;
  NSMutableArray<CHHapticEvent*>* events = [NSMutableArray array];
  for (const HapticEvent& event : pattern) {
    NSMutableArray<CHHapticEventParameter*>* parameters = [@[
      MakeParameter(CHHapticEventParameterIDHapticIntensity, event.intensity),
      MakeParameter(CHHapticEventParameterIDHapticSharpness, event.sharpness)
    ] mutableCopy];
    if (event.duration > 0.0f) {
      [parameters addObject:MakeParameter(CHHapticEventParameterIDReleaseTime,
                                          kRelease)];
      [events addObject:[[CHHapticEvent alloc]
                            initWithEventType:CHHapticEventTypeHapticContinuous
                                   parameters:parameters
                                 relativeTime:event.time
                                     duration:event.duration]];
    } else {
      [events addObject:[[CHHapticEvent alloc]
                            initWithEventType:CHHapticEventTypeHapticTransient
                                   parameters:parameters
                                 relativeTime:event.time]];
    }
  }
  return [[CHHapticPattern alloc] initWithEvents:events
                                      parameters:@[]
                                           error:nil];
}

// Instead of what still runs. An empty pattern only stops it.
void PlayHapticsIos(const std::vector<HapticEvent>& pattern) {
  CHHapticPattern* made = pattern.empty() ? nil : MakePatternIos(pattern);
  if (made) {
    [Haptics() play:made];
  } else {
    [Haptics() stop];
  }
}

}  // namespace wiesel
