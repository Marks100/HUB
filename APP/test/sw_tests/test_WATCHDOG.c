/*! \file
*               Author: mstewart
*   \brief      The watchdog - software test
*
*   \details    The firmware starts the independent watchdog (wdg_cfg_s, 5 s) just before the scheduler, and feeds it from the last row of the
*               schedule, through WDGM: only while every supervised row ran as often as expected. The virtual STM32 counts the watchdog
*               down on the clock of the test and resets the ECU when it reaches 0 (vhw_core_get_system_resets). A test runs the ECU for
*               more than the timeout and sees no reset, and stops the scheduler's tick (SysTick, as a clock failure would) and sees one.
*               Every test case starts as a virgin ECU (setUp, SW_TEST_STUBS.c).
*/
#include "unity.h"
#include "test_timing.h"

#include "INTEGRATION_STUBS.h"

#include "vhw.h"

#include "TMD_INIT.h"
#include "TMD_TIME.h"

#include "SW_TEST_STUBS.h"

#define TEST_WATCHDOG_TIMEOUT_MS        ( 5000u )    /* wdg_cfg_s.timeout_ms */
#define TEST_WATCHDOG_MARGIN_MS         ( 500u )     /* past the timeout: the kick before the tick stopped was up to a supervision cycle ago */

/*!
****************************************************************************************************
*
*   \brief         Every test case starts as a virgin ECU
*
*   \author        mstewart
*
*   \return        none
*
*****************************************************************************************************/
void setUp( void )
{
    TMD_INIT_init( &sw_test_init_cfg_g );

    TEST_TIMING_START();
}

void tearDown( void )
{
    TEST_TIMING_STOP();
}

/*!
****************************************************************************************************
*
*   \brief         Verify the watchdog does not reset an ECU that is running: three timeouts go by with the scheduler on, and none resets it
*
*   \author        mstewart
*
*   \return        none
*
*****************************************************************************************************/
void test_the_watchdog_does_not_reset_an_ecu_that_is_running( void )
{
    u32_t resets_before = vhw_core_get_system_resets();

    TMD_TIME_advance_time_ms( 3u * TEST_WATCHDOG_TIMEOUT_MS );

    TEST_ASSERT_EQUAL_UINT32( resets_before, vhw_core_get_system_resets() );
}

/*!
****************************************************************************************************
*
*   \brief         Verify the watchdog resets the ECU once when the scheduler's tick stops: nothing then kicks it (and it is running at all,
*                  or the test above would say nothing)
*
*   \author        mstewart
*
*   \return        none
*
*****************************************************************************************************/
void test_the_watchdog_resets_the_ecu_when_the_tick_stops( void )
{
    u32_t resets_before = vhw_core_get_system_resets();

    TMD_TIME_advance_time_ms( TEST_WATCHDOG_MARGIN_MS );
    SysTick->CTRL = 0u;    /* the clock of the scheduler fails */
    TMD_TIME_advance_time_ms( TEST_WATCHDOG_TIMEOUT_MS + TEST_WATCHDOG_MARGIN_MS );

    TEST_ASSERT_EQUAL_UINT32( resets_before + 1u, vhw_core_get_system_resets() );
}