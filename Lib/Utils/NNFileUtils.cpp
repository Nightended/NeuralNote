//
// Created by Damien Ronssin on 11.08.26.
//

#include "NNFileUtils.h"

#include <algorithm>

#include "ModelManifest.h"

namespace NNFileUtils
{

namespace
{
juce::File applicationData()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
}
}

juce::File getNeuralNoteDirectory()
{
#if NEURALNOTE_ZHCN_STANDALONE
    const auto customPath = juce::SystemStats::getEnvironmentVariable("NEURALNOTE_ZHCN_DATA_DIR", {});
    if (juce::File::isAbsolutePath(customPath)) {
        return juce::File(customPath);
    }
    return applicationData().getChildFile("NeuralNote zh-CN");
#else
    return applicationData().getChildFile("NeuralNote");
#endif
}

juce::File getModelsDirectory()
{
#if NEURALNOTE_ZHCN_STANDALONE
    struct Preference {
        juce::CriticalSection lock;
        juce::Time lastModified;
        juce::String path;
    };
    static Preference preference;
    const juce::ScopedLock guard(preference.lock);
    const auto file = getModelsDirectoryPreferenceFile();
    const auto modified = file.getLastModificationTime();
    if (modified != preference.lastModified) {
        preference.path = file.loadFileAsString().trimEnd();
        preference.lastModified = modified;
    }
    if (juce::File::isAbsolutePath(preference.path)) {
        return juce::File(preference.path);
    }
#endif
    return getNeuralNoteDirectory().getChildFile("models");
}

#if NEURALNOTE_ZHCN_STANDALONE
juce::File getModelsDirectoryPreferenceFile()
{
    return getNeuralNoteDirectory().getChildFile("model-directory.txt");
}

juce::File getOriginalModelsDirectory()
{
    return applicationData().getChildFile("NeuralNote").getChildFile("models");
}
#endif

juce::File getGlobalSettingsFile()
{
    return getNeuralNoteDirectory().getChildFile("global.settings");
}

juce::File getRecordingsDirectory()
{
    return getNeuralNoteDirectory().getChildFile("recordings");
}

juce::File getCrashReportsDirectory()
{
    return getNeuralNoteDirectory().getChildFile("crashes");
}

juce::File getLogsDirectory()
{
    return getNeuralNoteDirectory().getChildFile("logs");
}

juce::File getMidiDragDirectory()
{
    return juce::File::getSpecialLocation(juce::File::tempDirectory)
#if NEURALNOTE_ZHCN_STANDALONE
        .getChildFile("neuralnote-zh-cn");
#else
        .getChildFile("neuralnote");
#endif
}

juce::File getDefaultMidiExportDirectory()
{
    return juce::File::getSpecialLocation(juce::File::SpecialLocationType::userMusicDirectory);
}

bool ensureDirectoryExists(const juce::File& inDirectory)
{
    return inDirectory.isDirectory() || inDirectory.createDirectory().wasOk();
}

juce::File getModelDownloadFile(ModelSize inModelSize)
{
    return getModelsDirectory().getChildFile(getModelManifestEntry(inModelSize).fileName);
}

juce::File getModelFile(ModelSize inModelSize)
{
    const auto localFile = getModelDownloadFile(inModelSize);
#if NEURALNOTE_ZHCN_STANDALONE
    const auto& entry = getModelManifestEntry(inModelSize);
    if (localFile.getSize() != entry.numBytes) {
        const auto originalFile = getOriginalModelsDirectory().getChildFile(entry.fileName);
        if (originalFile.getSize() == entry.numBytes) {
            return originalFile;
        }
    }
#endif
    return localFile;
}

bool isModelInstalled(ModelSize inModelSize)
{
    // getSize is 0 for a file that does not exist, and no checkpoint is empty.
    return getModelFile(inModelSize).getSize() == getModelManifestEntry(inModelSize).numBytes;
}

bool isAnyModelInstalled()
{
    return std::any_of(ALL_MODEL_SIZES.begin(), ALL_MODEL_SIZES.end(), isModelInstalled);
}

std::optional<ModelSize> getInstalledModelSize(ModelSize inPreferred)
{
    if (isModelInstalled(inPreferred)) {
        return inPreferred;
    }

    if (isModelInstalled(DEFAULT_MODEL_SIZE)) {
        return DEFAULT_MODEL_SIZE;
    }

    for (const ModelSize size: ALL_MODEL_SIZES) {
        if (isModelInstalled(size)) {
            return size;
        }
    }

    return std::nullopt;
}

juce::File getModelPartFile(ModelSize inModelSize)
{
    return getModelsDirectory().getChildFile(getModelPartFileName(inModelSize));
}

juce::String getModelPartFileName(ModelSize inModelSize)
{
    const ModelManifestEntry& entry = getModelManifestEntry(inModelSize);
    return juce::String(entry.fileName) + "." + juce::String(entry.sha256).substring(0, 8) + ".part";
}

juce::String getModelDownloadLockName(ModelSize inModelSize)
{
    return "NeuralNoteModelDownload_" + juce::String(modelSizeToString(inModelSize));
}

void openDirectory(const juce::File& inDirectory)
{
    if (ensureDirectoryExists(inDirectory)) {
        inDirectory.startAsProcess();
    }
}

bool isRecordingFile(const juce::File& inFile)
{
    // The name is checked as well as the parent, so an audio file the user dropped from that
    // directory is never mistaken for one of ours.
    return inFile.getParentDirectory() == getRecordingsDirectory()
           && inFile.getFileName().startsWith(RECORDING_FILENAME_PREFIX);
}

std::filesystem::path toPath(const juce::File& inFile)
{
#if JUCE_WINDOWS
    return {inFile.getFullPathName().toWideCharPointer()};
#else
    return {inFile.getFullPathName().toStdString()};
#endif
}

juce::String getMidiExportFileName(const juce::String& inSourceAudioFileName)
{
    if (inSourceAudioFileName.isEmpty()) {
        return "NNTranscription.mid";
    }

    return inSourceAudioFileName + "_NNTranscription.mid";
}

} // namespace NNFileUtils
