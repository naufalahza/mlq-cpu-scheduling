#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <format>
#include <string>

TEST(ToolchainSetup, Cpp23FormatAndJsonWork) {
    nlohmann::json payload = {
        {"project", "MLQ CPU Scheduler"},
        {"cpp_standard", 23}
    };

    const std::string formatted = std::format("{} (C++{})",
                                              payload.at("project").get<std::string>(),
                                              payload.at("cpp_standard").get<int>());
    EXPECT_EQ(formatted, "MLQ CPU Scheduler (C++23)");
}
