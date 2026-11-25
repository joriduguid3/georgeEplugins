// Runs every juce::UnitTest compiled into this executable.
// Build target: ShaperFauxTests. Run it with `ctest` or directly.
#include <juce_events/juce_events.h>

int main()
{
    // Some JUCE classes (e.g. parameters) expect JUCE's message system to exist.
    juce::ScopedJuceInitialiser_GUI juceInit;

    juce::UnitTestRunner runner;
    runner.setAssertOnFailure (false);
    runner.runTestsInCategory ("ShaperFaux");   // only our tests, not JUCE's own

    int failures = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
        failures += runner.getResult (i)->failures;

    std::cout << (failures == 0 ? "All tests passed" : "TESTS FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
