// Custom Catch2 main with default durations enabled
// This ensures timing is shown automatically in Xcode and command line

#include <catch2/catch_session.hpp>

int main(int argc, char* argv[]) {
    Catch::Session session;
    
    // Enable durations by default (shows timing for all tests)
    session.configData().showDurations = Catch::ShowDurations::Always;
    
    // Parse command line arguments (allows overriding defaults)
    int returnCode = session.applyCommandLine(argc, argv);
    if (returnCode != 0) {
        return returnCode;
    }
    
    // Run tests
    return session.run();
}
