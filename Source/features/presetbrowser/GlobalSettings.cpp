#include "GlobalSettings.h"
#include "../state/SafeXml.h"

namespace gapfill::settings
{

namespace
{
    // Weak: the instance lives exactly as long as its users (editor, panels) and is destroyed
    // with them. A process-lifetime static owner outlived JUCE's own statics at plugin
    // unload: its PropertiesFile timer then touched the already-destroyed ShutdownDetector
    // (use-after-free; pluginval exited -11 after SUCCESS on Linux).
    std::weak_ptr<GlobalSettings>& sharedSlot()
    {
        static std::weak_ptr<GlobalSettings> instance;
        return instance;
    }

    juce::File& testFileOverride()
    {
        static juce::File file;
        return file;
    }

    const char* favouritesKey = "favourites";
}

GlobalSettings::GlobalSettings (const juce::File& f) : file (f)
{
    juce::PropertiesFile::Options options;
    options.storageFormat = juce::PropertiesFile::storeAsXML;
    options.millisecondsBeforeSaving = 500;       // debounce: written 500 ms after the last change
    options.processLock = nullptr;

    // A file that exists but is not valid XML is treated as unreadable: defaults apply.
    if (file.existsAsFile())
    {
        const auto parsed = state::parseUntrustedXml (file, 2 * 1024 * 1024 - 1);
        usable = parsed != nullptr;
    }
    else
    {
        missing = true;
        usable = file.getParentDirectory().isDirectory() || file.getParentDirectory().createDirectory().wasOk();
    }

    props = std::make_unique<juce::PropertiesFile> (file, options);

    if (! usable)
        props->clear();                           // ignore whatever half-parsed content there was
}

GlobalSettings::~GlobalSettings()
{
    flush();
}

std::shared_ptr<GlobalSettings> GlobalSettings::shared()
{
    auto& slot = sharedSlot();

    if (auto existing = slot.lock())
        return existing;

    const auto& overrideFile = testFileOverride();
    auto created = std::make_shared<GlobalSettings> (overrideFile == juce::File() ? defaultFile() : overrideFile);
    slot = created;
    return created;
}

juce::File GlobalSettings::defaultFile()
{
    if (const auto env = juce::SystemStats::getEnvironmentVariable ("GAPFILL_SETTINGS_FILE", {}); env.isNotEmpty())
        return juce::File (env);

   #ifdef GAPFILL_UNIT_TESTS
    return juce::File::getSpecialLocation (juce::File::tempDirectory)
             .getChildFile ("gapfill-unit-test-settings-" + juce::String::toHexString (juce::Time::currentTimeMillis()) + ".xml");
   #else
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
             .getChildFile ("GapFill").getChildFile ("settings.xml");
   #endif
}

void GlobalSettings::useFileForTests (const juce::File& f)
{
    testFileOverride() = f;
    sharedSlot().reset();
}

int GlobalSettings::getInt (const juce::String& key, int fallback) const
{
    return props->getIntValue (key, fallback);
}

void GlobalSettings::setInt (const juce::String& key, int value)
{
    props->setValue (key, value);
}

bool GlobalSettings::getBool (const juce::String& key, bool fallback) const
{
    return props->getBoolValue (key, fallback);
}

void GlobalSettings::setBool (const juce::String& key, bool value)
{
    props->setValue (key, value);
}

juce::String GlobalSettings::getString (const juce::String& key, const juce::String& fallback) const
{
    return props->getValue (key, fallback);
}

void GlobalSettings::setString (const juce::String& key, const juce::String& value)
{
    if (value.length() <= 128)
        props->setValue (key, value);
}

juce::StringArray GlobalSettings::getFavourites() const
{
    auto list = juce::StringArray::fromLines (props->getValue (favouritesKey, {}));
    list.removeEmptyStrings();
    list.removeDuplicates (false);

    while (list.size() > kMaxFavourites)
        list.remove (list.size() - 1);

    return list;
}

bool GlobalSettings::isFavourite (const juce::String& identity) const
{
    return getFavourites().contains (identity);
}

bool GlobalSettings::setFavourite (const juce::String& identity, bool on)
{
    if (identity.isEmpty() || identity.length() > kMaxFavouriteLength || identity.containsAnyOf ("\r\n"))
        return false;

    // Another plug-in instance may have changed the file: merge by re-reading before we mutate.
    if (usable && props != nullptr && file.existsAsFile())
        { props->saveIfNeeded(); props->reload(); }

    auto list = getFavourites();

    if (on)
    {
        if (! list.contains (identity))
        {
            if (list.size() >= kMaxFavourites)
                return false;

            list.add (identity);
        }
    }
    else
    {
        list.removeString (identity);
    }

    props->setValue (favouritesKey, list.joinIntoString ("\n"));
    return on;
}

bool GlobalSettings::isWritable() const
{
    return usable && file.getParentDirectory().isDirectory() && file.getParentDirectory().hasWriteAccess()
            && (! file.existsAsFile() || file.hasWriteAccess());
}

void GlobalSettings::flush()
{
    if (props != nullptr && usable)
        props->saveIfNeeded();
}

} // namespace gapfill::settings
