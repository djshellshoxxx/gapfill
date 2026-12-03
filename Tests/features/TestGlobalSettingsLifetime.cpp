// GlobalSettings must not be owned for the whole process: a static owner outlived JUCE's
// own statics at plugin unload, and its PropertiesFile timer then used the destroyed
// ShutdownDetector (pluginval on Linux exited -11 after SUCCESS).

#include "../TestFramework.h"

#include "features/presetbrowser/GlobalSettings.h"

#include <juce_core/juce_core.h>

#include <memory>

using namespace gapfill;

GF_TEST (GlobalSettings, the_shared_instance_dies_with_its_last_holder_and_values_persist)
{
    const auto file = juce::File::createTempFile ("settings.xml");
    settings::GlobalSettings::useFileForTests (file);

    std::weak_ptr<settings::GlobalSettings> observer;
    {
        auto first = settings::GlobalSettings::shared();
        auto second = settings::GlobalSettings::shared();
        GF_EXPECT (first == second);                    // one instance while it is held
        first->setInt ("lifetimeProbe", 42);
        observer = first;
    }

    GF_EXPECT (observer.expired());                     // nothing static keeps it (or its timer) alive
    GF_EXPECT (settings::GlobalSettings::shared()->getInt ("lifetimeProbe", 0) == 42);  // flushed on release
    file.deleteFile();
}
