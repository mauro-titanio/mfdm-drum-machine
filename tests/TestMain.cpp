#include <iostream>
#include <string>
#include <vector>
#include <functional>
#include "Parameters.h"

namespace volt10::tests
{
bool runDspUtilsTests(std::string& errOut);
bool runBD1Tests(std::string& errOut);
bool runBD2Tests(std::string& errOut);
bool runMachineTests(std::string& errOut);
bool runSnareTests(std::string& errOut);
bool runClapTests(std::string& errOut);
bool runRimshotTests(std::string& errOut);
bool runHiHatsTests(std::string& errOut);
bool runCymbalsTests(std::string& errOut);
bool runMasterTests(std::string& errOut);
bool runSequencerTests(std::string& errOut);
bool runStorageTests(std::string& errOut);
bool runSyncTests(std::string& errOut);
bool runProcessorIntegrationTests(std::string& errOut);
}

int main(int argc, char** argv)
{
    std::string filter = (argc > 1) ? argv[1] : "";

    struct TestCase
    {
        std::string name;
        std::function<bool(std::string&)> fn;
    };

    std::vector<TestCase> suite = {
        { "Parameters", [](std::string& err) {
            auto layout = volt10::createParameterLayout();
            (void)layout;
            (void)err;
            return true;
        }},
        { "DspUtils", volt10::tests::runDspUtilsTests },
        { "BD1", volt10::tests::runBD1Tests },
        { "BD2", volt10::tests::runBD2Tests },
        { "Machine", volt10::tests::runMachineTests },
        { "Snare", volt10::tests::runSnareTests },
        { "Clap", volt10::tests::runClapTests },
        { "Rimshot", volt10::tests::runRimshotTests },
        { "HiHats", volt10::tests::runHiHatsTests },
        { "Cymbals", volt10::tests::runCymbalsTests },
        { "Master", volt10::tests::runMasterTests },
        { "Sequencer", volt10::tests::runSequencerTests },
        { "Storage", volt10::tests::runStorageTests },
        { "Sync", volt10::tests::runSyncTests },
        { "ProcessorIntegration", volt10::tests::runProcessorIntegrationTests }
    };

    int passed = 0;
    int failed = 0;

    for (const auto& t : suite)
    {
        if (!filter.empty() && t.name.find(filter) == std::string::npos)
            continue;

        std::string err;
        if (t.fn(err))
        {
            std::cout << "[PASS] " << t.name << "\n";
            ++passed;
        }
        else
        {
            std::cerr << "[FAIL] " << t.name << ": " << err << "\n";
            ++failed;
        }
    }

    std::cout << "Summary: " << passed << " passed, " << failed << " failed.\n";
    return failed == 0 ? 0 : 1;
}
