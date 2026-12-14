#include <gtest/gtest.h>

#include <format>
#include <string>

TEST(ToolchainSetup, Cpp23FormatWorks) {
    const std::string project = "MLQ CPU Scheduler";
    constexpr int cpp_standard = 23;

    const std::string formatted = std::format("{} (C++{})", project, cpp_standard);
    EXPECT_EQ(formatted, "MLQ CPU Scheduler (C++23)");
}
