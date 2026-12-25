#pragma once

// Short pulses on the controller the press came from; nobody else's vibrates. Everything runs on the main thread: a pulse
// starts at once and tick(), called once a turn, ends it.

namespace ryazhenka::haptics {

void configure(bool on, bool buttons, bool touch);    ///< the settings of Ryazhahand
void from(int pad, bool touch);    ///< whose press or touch comes next: 0 - the console, 1-8 - a player
void tick();
void exit();                       ///< before the program ends: nothing is left vibrating

void focus();                      ///< the choice moved
void click();                      ///< pressed
void success();                    ///< something is done
void error();                      ///< twice: it cannot be done

}  // namespace ryazhenka::haptics
