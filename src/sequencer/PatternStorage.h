#pragma once

#include "SequencerData.h"
#include <juce_core/juce_core.h>

namespace volt10::seq
{

class PatternStorage
{
public:
    static juce::String toJsonString(const SequencerMemory& mem);
    static bool fromJsonString(const juce::String& jsonText, SequencerMemory& outMem);

    static bool saveBackupToFile(const SequencerMemory& mem, const juce::File& file);
    static bool loadBackupFromFile(const juce::File& file, SequencerMemory& outMem);

    static juce::File getDefaultMemoryFile();
};

} // namespace volt10::seq
