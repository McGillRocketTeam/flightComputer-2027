/* 
 * energize_breakout.cpp
 * 
 * Created on: Nov 30, 2026
 *     Author: Michael Zhou
 *     Refactoring from Jasper's code in FC 2026
 */

#ifndef MRT_ENERGIZEBREAKOUT_ENERGIZE_BREAKOUT_HPP_
#define MRT_ENERGIZEBREAKOUT_ENERGIZE_BREAKOUT_HPP_

#include <cstdint>
#include <gpio.h>

// channel numbers corresponding to names
typedef enum {
    ENERGIZE_CHANNEL_MAIN = 1,
    ENERGIZE_CHANNEL_DROGUE = 2
} EnergizeBreakoutChannelNumber_t;

// when reading all inputs and outputs, booleans are packed into a single uint8_t
// this enum defined the positions of the values, where 0 = LSB, 8 = MSB
// arming is done through a physical pull pin this year, so there is only energize and continuity
// [0 0 0 0 0 0 energize_setting continuity]
typedef enum {
    BIT_POSITION_CONTINUITY = 0,
    BIT_POSITION_ENERGIZE_SETTING // = 1
} EnergizeBreakoutBitPositions_t;


class EnergizeBreakoutChannel {
private:
    // channel number and name should remain fixed after construction
    const char* const channel_name;
    const EnergizeBreakoutChannelNumber_t channel_number;

    // pin port and number
    GPIO_TypeDef* const port_out_energize;
    const uint8_t pin_out_energize;
    GPIO_TypeDef* const port_in_continuity;
    const uint8_t pin_in_continuity;

    uint8_t energize_setting; // acts as a bool
      /* this year's hardware configuration does not let us read the intended 
       * setting from a pin. The intended setting is stored as a data member, 
       * which is updated whenever energize() or de_energize() is called
       */
    
    #pragma region delegating constructor
    /* delegating constructor
     * Because there are const data member, initialization list is needed in the 
     * public constructor. Then because it takes logic (a switch statement) to 
     * determine the values of these const data member, a static function is 
     * needed.
     * The static function puts these values in a struct, which is then unpacked
     * by a private constructor, called the target constructor. The public 
     * constructor calls the private one to achieve construction.
     */
    struct ChannelPinCorrespondence {
        GPIO_TypeDef* const port_out_energize;
        const uint8_t pin_out_energize;
        GPIO_TypeDef* const port_in_continuity;
        const uint8_t pin_in_continuity;
    };

    static ChannelPinCorrespondence resolve_channel_pin_correspondence(EnergizeBreakoutChannelNumber_t channel_number);

    // target constructor. everything is initialized in its list here
    EnergizeBreakoutChannel(
        ChannelPinCorrespondence cpc,
        char* channel_name, 
        EnergizeBreakoutChannelNumber_t channel_number
        );
    #pragma endregion

    // functions that actually do things
    void set_energize_state(bool state);

public:
    // getters
    const char* get_channel_name() const {return channel_name;}
    EnergizeBreakoutChannelNumber_t get_channel_number() const {return channel_number;}

    // constructor
    // see doc comment under pragma region delegating constructor
    EnergizeBreakoutChannel(char* channel_name, EnergizeBreakoutChannelNumber_t channel_number);

    // functions that actually do things
    void energize();
    void de_energize();
    
    // the only thing we read this year is the continuity. So there is no need 
    // for a flexible read_pin function that can read any pin
    uint8_t read_continuity() const;

    // wrapper to read all inputs and outputs in one call
    uint8_t read_all() const;
};

#endif /* MRT_ENERGIZEBREAKOUT_ENERGIZE_BREAKOUT_HPP_ */