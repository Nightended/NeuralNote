#pragma once

#include <JuceHeader.h>

#if NEURALNOTE_ZHCN_STANDALONE
namespace ModelDirectoryMigration
{
struct Result {
    bool changed = false;
    juce::String message;
};

/** Runs on a worker thread. A cancelled or failed move keeps the active directory. */
Result moveTo(const juce::File& inDirectory,
              const std::function<bool()>& inShouldCancel,
              const std::function<void(double)>& inProgress);
}
#endif
