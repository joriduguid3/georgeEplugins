// Runs every juce::UnitTest compiled into this executable.
// Build target: ShaperFauxTests. Run it with `ctest` or directly.
#include <juce_core/juce_core.h>

int main()
{
    juce::UnitTestRunner runner;
    runner.setAssertOnFailure (false);
    runner.runTestsInCategory ("ShaperFaux");   // only our tests, not JUCE's own

    int failures = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
        failures += runner.getResult (i)->failures;

    std::cout << (failures == 0 ? "All tests passed" : "TESTS FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
