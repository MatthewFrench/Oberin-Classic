#include <catch2/catch_session.hpp>
#include <catch2/reporters/catch_reporter_event_listener.hpp>
#include <catch2/reporters/catch_reporter_registrars.hpp>
#include <catch2/catch_test_case_info.hpp>
#include <vector>
#include <string>
#include <sstream>
#include <iostream>
#include <set>
#include "test_timing.h"

namespace {
std::string QuoteCatchTestSpec(const std::string& rawName) {
    std::string quoted;
    quoted.reserve(rawName.size() + 2);
    quoted.push_back('"');
    for (const char c : rawName) {
        if (c == '\\' || c == '"') {
            quoted.push_back('\\');
        }
        quoted.push_back(c);
    }
    quoted.push_back('"');
    return quoted;
}

std::string FallbackTestCaseNameFromTimingLabel(const std::string& timingLabel) {
    const size_t sectionSep = timingLabel.find(" > ");
    if (sectionSep == std::string::npos) {
        return timingLabel;
    }
    return timingLabel.substr(0, sectionSep);
}

std::string BuildValidationFilterSpec(
    const std::vector<PerformanceHistory::PendingTimingCandidate>& candidates,
    size_t* outUniqueTestCount)
{
    std::set<std::string> uniqueTests;
    for (const auto& candidate : candidates) {
        std::string mappedTest = candidate.catchTestCaseName;
        if (mappedTest.empty()) {
            mappedTest = FallbackTestCaseNameFromTimingLabel(candidate.testName);
        }
        if (!mappedTest.empty() && mappedTest != "<null>") {
            uniqueTests.insert(mappedTest);
        }
    }

    if (outUniqueTestCount) {
        *outUniqueTestCount = uniqueTests.size();
    }

    if (uniqueTests.empty()) {
        return {};
    }

    std::ostringstream spec;
    bool first = true;
    for (const std::string& testName : uniqueTests) {
        if (!first) {
            spec << ',';
        }
        first = false;
        spec << QuoteCatchTestSpec(testName);
    }

    return spec.str();
}
}  // namespace

// Custom listener that tracks failures and prints summary at end
class FailureSummaryListener : public Catch::EventListenerBase {
public:
    using Catch::EventListenerBase::EventListenerBase;

    struct FailureInfo {
        std::string testName;
        std::string location;
        std::string message;
    };
    
    std::vector<FailureInfo> failures;

    void testRunStarting(Catch::TestRunInfo const& testRunInfo) override {
        (void)testRunInfo;
        failures.clear();
        currentTestName.clear();
        PerformanceHistory::ClearCurrentCatchTestCaseName();
    }

    void assertionEnded(Catch::AssertionStats const& assertionStats) override {
        if (assertionStats.assertionResult.getResultType() == Catch::ResultWas::ExpressionFailed ||
            assertionStats.assertionResult.getResultType() == Catch::ResultWas::ExplicitFailure) {
            
            FailureInfo info;
            info.testName = currentTestName;
            
            std::ostringstream oss;
            oss << assertionStats.assertionResult.getSourceInfo().file << ":" 
                << assertionStats.assertionResult.getSourceInfo().line;
            info.location = oss.str();
            
            auto msgRef = assertionStats.assertionResult.getMessage();
            info.message = std::string(msgRef.begin(), msgRef.end());
            failures.push_back(info);
        }
    }

    void testCaseStarting(Catch::TestCaseInfo const& testInfo) override {
        currentTestName = std::string(testInfo.name);
        PerformanceHistory::SetCurrentCatchTestCaseName(currentTestName);
    }

    void testCaseEnded(Catch::TestCaseStats const& testCaseStats) override {
        (void)testCaseStats;
        currentTestName.clear();
        PerformanceHistory::ClearCurrentCatchTestCaseName();
    }

    void testRunEnded(Catch::TestRunStats const& testRunStats) override {
        (void)testRunStats;
        if (!failures.empty()) {
            std::cerr << "\n========================================\n";
            std::cerr << "FAILURE SUMMARY (" << failures.size() << " failed assertions)\n";
            std::cerr << "========================================\n";
            
            for (size_t i = 0; i < failures.size(); ++i) {
                std::cerr << "\n[" << (i+1) << "] " << failures[i].testName << "\n";
                std::cerr << "    Location: " << failures[i].location << "\n";
                if (!failures[i].message.empty()) {
                    std::cerr << "    Message: " << failures[i].message << "\n";
                }
            }
            
            std::cerr << "\n========================================\n";
        }
    }

private:
    std::string currentTestName;
};

CATCH_REGISTER_LISTENER(FailureSummaryListener)

// Custom main that configures Catch2 with failure summary
int main(int argc, char* argv[]) {
    Catch::Session session;
    int returnCode = session.applyCommandLine(argc, argv);
    if (returnCode != 0) {
        return returnCode;
    }

    PerformanceHistory::BeginProbeTimingPersistence();
    const int probeResult = session.run();
    const auto candidates = PerformanceHistory::GetProbeTimingCandidates();

    if (probeResult != 0 || candidates.empty()) {
        PerformanceHistory::BeginDirectTimingPersistence();
        return probeResult;
    }

    std::cerr << "\n[TIMING] validating " << candidates.size()
              << " significant timing candidate(s) with a second pass...\n";

    size_t validationTestCount = 0;
    const std::string validationSpec = BuildValidationFilterSpec(candidates, &validationTestCount);
    if (!validationSpec.empty()) {
        auto validationConfig = session.configData();
        validationConfig.testsOrTags.clear();
        validationConfig.testsOrTags.push_back(validationSpec);
        session.useConfigData(validationConfig);
        std::cerr << "[TIMING] second pass constrained to "
                  << validationTestCount << " candidate test case(s).\n";
    }

    PerformanceHistory::BeginValidationTimingPersistence(candidates);
    const int validationResult = session.run();
    PerformanceHistory::BeginDirectTimingPersistence();
    return validationResult;
}
