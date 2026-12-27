#include "PresetManager.h"
#include "VOCBinaryData.h"

namespace voc::presets
{
namespace
{
    constexpr const char* kPresetTag = "VOCPreset";
    constexpr const char* kParamTag = "PARAM";
    constexpr int kPresetVersion = 1;

    // propriedades no estado do plugin (apvts.state)
    constexpr const char* kStateName = "presetName";
    constexpr const char* kStateCategory = "presetCategory";
}

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s)
    : apvts (s), root (defaultRootFolder())
{
    rescan();
    syncFromState();
}

juce::File PresetManager::defaultRootFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("THEEDLIMA").getChildFile ("VOC").getChildFile ("Presets");
}

void PresetManager::setRootFolder (const juce::File& f)
{
    root = f;
    rescan();
}

const juce::StringArray& PresetManager::factoryCategories()
{
    // SPACE (v1.1) vem depois: os numeros de Program Change das 4 primeiras categorias nao mudam
    static const juce::StringArray c { "POP", "ALTERNATIVE", "INDIE", "ELECTRONIC", "SPACE", "HARMONY LAB" };
    return c;
}

juce::String PresetManager::sanitiseName (const juce::String& s)
{
    return s.removeCharacters ("\\/:*?\"<>|").trim().substring (0, 48);
}

juce::File PresetManager::fileFor (const juce::String& category, const juce::String& name) const
{
    return root.getChildFile (sanitiseName (category)).getChildFile (sanitiseName (name) + kFileExtension);
}

//==============================================================================
juce::ValueTree PresetManager::parse (const juce::String& xmlText)
{
    if (auto xml = juce::parseXML (xmlText))
        if (xml->hasTagName (kPresetTag))
            return juce::ValueTree::fromXml (*xml);
    return {};
}

void PresetManager::rescan()
{
    presets.clear();
    loadFavorites();

    // fabrica: arquivos XML embutidos, em ordem de categoria e numero
    juce::Array<PresetInfo> factory;
    for (int i = 0; i < VOCBinary::namedResourceListSize; ++i)
    {
        const juce::String file (VOCBinary::originalFilenames[i]);
        if (! file.endsWith (".xml")) continue;
        int size = 0;
        const char* data = VOCBinary::getNamedResource (VOCBinary::namedResourceList[i], size);
        auto tree = parse (juce::String::fromUTF8 (data, size));
        if (! tree.isValid()) continue;
        PresetInfo info;
        info.name = tree.getProperty ("name").toString();
        info.category = tree.getProperty ("category").toString();
        info.factory = true;
        info.resource = file;
        factory.add (info);
    }
    std::sort (factory.begin(), factory.end(), [] (const PresetInfo& a, const PresetInfo& b)
    {
        const int ca = factoryCategories().indexOf (a.category), cb = factoryCategories().indexOf (b.category);
        return ca != cb ? ca < cb : a.resource < b.resource;
    });
    presets.addArray (factory);
    numFactory = factory.size();

    // usuario
    juce::Array<PresetInfo> user;
    if (root.isDirectory())
        for (const auto& entry : juce::RangedDirectoryIterator (root, true, juce::String ("*") + kFileExtension))
        {
            auto tree = parse (entry.getFile().loadFileAsString());
            if (! tree.isValid()) continue;
            PresetInfo info;
            info.name = entry.getFile().getFileNameWithoutExtension();
            info.category = entry.getFile().getParentDirectory().getFileName();
            info.file = entry.getFile();
            user.add (info);
        }
    std::sort (user.begin(), user.end(), [] (const PresetInfo& a, const PresetInfo& b)
    {
        return a.category != b.category ? a.category.compareNatural (b.category) < 0 : a.name.compareNatural (b.name) < 0;
    });
    presets.addArray (user);

    for (auto& p : presets)
        p.favorite = favorites.contains (p.favoriteKey());

    currentIndex = indexOf (getCurrentCategory(), getCurrentName());
}

juce::StringArray PresetManager::getCategories() const
{
    auto cats = factoryCategories();
    if (root.isDirectory())
        for (const auto& d : juce::RangedDirectoryIterator (root, false, "*", juce::File::findDirectories))
            cats.addIfNotAlreadyThere (d.getFile().getFileName());
    for (auto& p : presets)
        cats.addIfNotAlreadyThere (p.category);
    return cats;
}

int PresetManager::indexOf (const juce::String& category, const juce::String& name) const
{
    for (int i = 0; i < presets.size(); ++i)
        if (presets[i].category == category && presets[i].name == name)
            return i;
    return -1;
}

juce::String PresetManager::getCurrentName() const
{
    return apvts.state.getProperty (kStateName, "Default").toString();
}

juce::String PresetManager::getCurrentCategory() const
{
    return apvts.state.getProperty (kStateCategory, "INIT").toString();
}

//==============================================================================
juce::ValueTree PresetManager::loadTree (int index) const
{
    if (! juce::isPositiveAndBelow (index, presets.size())) return {};
    const auto& info = presets.getReference (index);
    if (info.factory)
    {
        for (int i = 0; i < VOCBinary::namedResourceListSize; ++i)
            if (info.resource == VOCBinary::originalFilenames[i])
            {
                int size = 0;
                const char* data = VOCBinary::getNamedResource (VOCBinary::namedResourceList[i], size);
                return parse (juce::String::fromUTF8 (data, size));
            }
        return {};
    }
    return parse (info.file.loadFileAsString());
}

void PresetManager::applyTree (const juce::ValueTree& preset, bool keyLock)
{
    std::map<juce::String, float> values;
    for (const auto& c : preset)
        if (c.hasType (kParamTag))
            values[c.getProperty ("id").toString()] = (float) (double) c.getProperty ("value");

    for (auto* prm : apvts.processor.getParameters())
    {
        auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm);
        if (r == nullptr) continue;
        const auto id = r->getParameterID();
        if (isSetupParam (id)) continue;

        float norm;
        if (auto it = values.find (id); it != values.end())
        {
            if (isKeyParam (id) && keyLock) continue;
            norm = r->convertTo0to1 (it->second);
        }
        else
        {
            if (isKeyParam (id)) continue;    // presets sem tonalidade nao mexem nela
            norm = r->getDefaultValue();
        }
        if (std::abs (r->getValue() - norm) > 1.0e-6f)
        {
            r->beginChangeGesture();
            r->setValueNotifyingHost (norm);
            r->endChangeGesture();
        }
    }
}

void PresetManager::setCurrent (int index, const juce::String& name, const juce::String& category)
{
    currentIndex = index;
    apvts.state.setProperty (kStateName, name, nullptr);
    apvts.state.setProperty (kStateCategory, category, nullptr);
    takeSnapshot();
}

ParamMap PresetManager::currentParams() const
{
    ParamMap m;
    for (auto* prm : apvts.processor.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
            m[r->getParameterID()] = r->convertFrom0to1 (r->getValue());
    return m;
}

juce::ValueTree PresetManager::makeTree (const ParamMap& values, const juce::String& name, const juce::String& category) const
{
    juce::ValueTree t (kPresetTag);
    t.setProperty ("name", name, nullptr);
    t.setProperty ("category", category, nullptr);
    t.setProperty ("version", kPresetVersion, nullptr);
    for (auto& [id, v] : values)
        if (! isSetupParam (id))
            t.appendChild (juce::ValueTree (kParamTag, { { "id", id }, { "value", v } }), nullptr);
    return t;
}

juce::ValueTree PresetManager::capture (const juce::String& name, const juce::String& category) const
{
    return makeTree (currentParams(), name, category);
}

void PresetManager::takeSnapshot()
{
    snapshot = currentParams();
}

void PresetManager::syncFromState()
{
    currentIndex = indexOf (getCurrentCategory(), getCurrentName());
    takeSnapshot();
}

bool PresetManager::isModified() const
{
    for (auto* prm : apvts.processor.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
        {
            const auto id = r->getParameterID();
            if (isSetupParam (id) || isKeyParam (id)) continue;
            auto it = snapshot.find (id);
            if (it == snapshot.end()) continue;
            if (std::abs (r->convertTo0to1 (it->second) - r->getValue()) > 1.0e-4f)
                return true;
        }
    return false;
}

//==============================================================================
bool PresetManager::save (const juce::String& rawName, const juce::String& rawCategory)
{
    const auto name = sanitiseName (rawName);
    auto category = sanitiseName (rawCategory);
    if (name.isEmpty()) return false;
    if (category.isEmpty()) category = "USER";

    const auto file = fileFor (category, name);
    if (! file.getParentDirectory().createDirectory()) return false;
    auto tree = capture (name, category);
    auto xml = tree.createXml();
    if (xml == nullptr || ! xml->writeTo (file)) return false;

    rescan();
    setCurrent (indexOf (category, name), name, category);
    return true;
}

bool PresetManager::rename (int index, const juce::String& rawName)
{
    if (! juce::isPositiveAndBelow (index, presets.size()) || presets[index].factory) return false;
    const auto name = sanitiseName (rawName);
    if (name.isEmpty()) return false;
    const auto info = presets[index];
    const auto target = fileFor (info.category, name);
    if (target.exists() && target != info.file) return false;

    auto tree = parse (info.file.loadFileAsString());
    tree.setProperty ("name", name, nullptr);
    auto xml = tree.createXml();
    if (xml == nullptr || ! xml->writeTo (target)) return false;
    if (target != info.file) info.file.deleteFile();

    const bool wasFav = info.favorite, wasCurrent = index == currentIndex;
    favorites.removeString (info.favoriteKey());
    rescan();
    const int newIndex = indexOf (info.category, name);
    if (wasFav && newIndex >= 0) toggleFavorite (newIndex);
    if (wasCurrent)
    {
        apvts.state.setProperty (kStateName, name, nullptr);
        currentIndex = newIndex;
    }
    return true;
}

bool PresetManager::remove (int index)
{
    if (! juce::isPositiveAndBelow (index, presets.size()) || presets[index].factory) return false;
    const auto info = presets[index];
    const bool ok = (useTrash && info.file.moveToTrash()) || info.file.deleteFile();
    if (! ok) return false;
    favorites.removeString (info.favoriteKey());
    saveFavorites();
    rescan();
    return true;
}

void PresetManager::toggleFavorite (int index)
{
    if (! juce::isPositiveAndBelow (index, presets.size())) return;
    const auto key = presets[index].favoriteKey();
    if (favorites.contains (key)) favorites.removeString (key);
    else favorites.add (key);
    presets.getReference (index).favorite = favorites.contains (key);
    saveFavorites();
}

bool PresetManager::createCategory (const juce::String& raw)
{
    const auto name = sanitiseName (raw);
    if (name.isEmpty()) return false;
    return root.getChildFile (name).createDirectory().wasOk();
}

void PresetManager::loadFavorites()
{
    favorites.clear();
    if (auto xml = juce::parseXML (root.getChildFile ("favorites.xml")))
        for (auto* e : xml->getChildIterator())
            favorites.add (e->getStringAttribute ("key"));
}

void PresetManager::saveFavorites() const
{
    juce::XmlElement xml ("VOCFavorites");
    for (auto& f : favorites)
        xml.createNewChildElement ("FAV")->setAttribute ("key", f);
    if (root.createDirectory().wasOk())
        xml.writeTo (root.getChildFile ("favorites.xml"));
}

//==============================================================================
std::vector<MindEngine::Template> PresetManager::factoryTemplates() const
{
    std::vector<MindEngine::Template> out;
    for (int i = 0; i < numFactory; ++i)
    {
        MindEngine::Template t;
        t.category = factoryCategories().indexOf (presets[i].category);
        // valores completos: padroes + diferencas do preset
        for (auto* prm : apvts.processor.getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
                if (! isSetupParam (r->getParameterID()) && ! isKeyParam (r->getParameterID()))
                    t.params[r->getParameterID()] = r->convertFrom0to1 (r->getDefaultValue());
        for (const auto& c : loadTree (i))
            if (c.hasType (kParamTag))
                t.params[c.getProperty ("id").toString()] = (float) (double) c.getProperty ("value");
        out.push_back (std::move (t));
    }
    return out;
}

void PresetManager::pushHistory (const juce::ValueTree& origin, const juce::ValueTree& generated)
{
    if (historyPos < 0)
    {
        history.clear();
        history.push_back (origin);
        historyPos = 0;
    }
    history.resize ((size_t) historyPos + 1);      // descarta o "refazer"
    history.push_back (generated);
    while ((int) history.size() > kHistorySize + 1)
        history.erase (history.begin());
    historyPos = (int) history.size() - 1;
}

juce::ValueTree PresetManager::historyStep (int delta)
{
    const int target = historyPos + delta;
    if (historyPos < 0 || ! juce::isPositiveAndBelow (target, (int) history.size())) return {};
    historyPos = target;
    return history[(size_t) target];
}
} // namespace voc::presets
