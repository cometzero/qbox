// SPDX-License-Identifier: BSD-3-Clause

#include <cci/utils/broker.h>
#include <gtest/gtest.h>
#include <realtimelimiter.h>

TEST(realtimelimiter, stalled_simulation_preserves_tick_period)
{
    gs::realtimelimiter limiter("limiter", false);
    limiter.p_RTquantum_ms.set_value(1.0);
    sc_core::sc_start(1, sc_core::SC_NS);

    // A slow model can hold simulation time still for several host ticks.
    limiter.enable();
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    limiter.disable();

    EXPECT_GT(limiter.runto, sc_core::sc_time(2, sc_core::SC_MS));
    EXPECT_DOUBLE_EQ(limiter.p_RTquantum_ms.get_value(), 1.0);
}

int sc_main(int argc, char** argv)
{
    cci_utils::consuming_broker broker("global_broker");
    cci_register_broker(broker);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
