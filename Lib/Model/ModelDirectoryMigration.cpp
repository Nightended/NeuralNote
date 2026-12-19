#include "ModelDirectoryMigration.h"

#if NEURALNOTE_ZHCN_STANDALONE
#include "ModelManifest.h"
#include "NNFileUtils.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace ModelDirectoryMigration
{
namespace
{
struct ModelFile {
    juce::File source;
    juce::File target;
    std::unique_ptr<juce::TemporaryFile> temporary;
    juce::int64 size;
};

constexpr int BUFFER_SIZE = 1 << 20;

bool isOriginalCache(const juce::File& directory)
{
    const auto original = NNFileUtils::getOriginalModelsDirectory().getLinkedTarget();
    return directory == original || directory.isAChildOf(original);
}

bool copyToTemporary(const ModelFile& file, juce::int64& copied, juce::int64 total,
                     const std::function<bool()>& shouldCancel, const std::function<void(double)>& progress)
{
    juce::FileInputStream input(file.source);
    juce::FileOutputStream output(file.temporary->getFile());
    if (!input.openedOk() || !output.openedOk()) {
        return false;
    }
    juce::HeapBlock<char> buffer(BUFFER_SIZE);
    auto remaining = file.size;
    while (remaining > 0 && !shouldCancel()) {
        const int bytes = input.read(buffer.get(), static_cast<int>(std::min<juce::int64>(remaining, BUFFER_SIZE)));
        if (bytes <= 0 || !output.write(buffer.get(), static_cast<size_t>(bytes))) {
            return false;
        }
        remaining -= bytes;
        copied += bytes;
        progress(0.9 * static_cast<double>(copied) / static_cast<double>(total));
    }
    output.flush();
    return remaining == 0 && output.getStatus().wasOk();
}

bool sameContents(const juce::File& first, const juce::File& second)
{
    auto remaining = first.getSize();
    if (remaining != second.getSize()) {
        return false;
    }
    juce::FileInputStream left(first), right(second);
    if (!left.openedOk() || !right.openedOk()) {
        return false;
    }
    juce::HeapBlock<char> leftBuffer(BUFFER_SIZE), rightBuffer(BUFFER_SIZE);
    while (remaining > 0) {
        const auto bytes = static_cast<int>(std::min<juce::int64>(remaining, BUFFER_SIZE));
        if (left.read(leftBuffer.get(), bytes) != bytes || right.read(rightBuffer.get(), bytes) != bytes
            || std::memcmp(leftBuffer.get(), rightBuffer.get(), static_cast<size_t>(bytes)) != 0) {
            return false;
        }
        remaining -= bytes;
    }
    return left.isExhausted() && right.isExhausted();
}
}

Result moveTo(const juce::File& inDirectory, const std::function<bool()>& inShouldCancel,
              const std::function<void(double)>& inProgress)
{
    juce::InterProcessLock directoryLock(NNFileUtils::MODEL_DIRECTORY_LOCK);
    if (!directoryLock.enter(0)) {
        return {false, TRANS("A model is loading or moving. Try again when it finishes.")};
    }
    std::vector<std::unique_ptr<juce::InterProcessLock>> downloadLocks;
    for (const auto size: ALL_MODEL_SIZES) {
        auto lock = std::make_unique<juce::InterProcessLock>(NNFileUtils::getModelDownloadLockName(size));
        if (!lock->enter(0)) {
            return {false, TRANS("Stop model downloads before changing the folder.")};
        }
        downloadLocks.push_back(std::move(lock));
    }

    const auto source = NNFileUtils::getModelsDirectory().getLinkedTarget();
    const auto target = inDirectory.getLinkedTarget();
    if (source == target) {
        return {};
    }
    if (isOriginalCache(source) || isOriginalCache(target)) {
        return {false, TRANS("Choose a folder outside the original NeuralNote model folder.")};
    }
    if (!target.isDirectory() || !target.hasWriteAccess()) {
        return {false, TRANS("The selected folder cannot be written to.")};
    }

    const auto conflict = [](const juce::File& file) -> Result {
        return {false, TRANS("The selected folder contains a different file named {file}.")
                           .replace("{file}", file.getFileName())};
    };
    std::vector<ModelFile> files;
    juce::int64 total = 0;
    for (const auto size: ALL_MODEL_SIZES) {
        for (const auto& name: {juce::String(getModelManifestEntry(size).fileName), NNFileUtils::getModelPartFileName(size)}) {
            const auto from = source.getChildFile(name);
            const auto to = target.getChildFile(name);
            if (from.isSymbolicLink() || to.isSymbolicLink()) {
                return {false, TRANS("A model file is a link: {file}").replace("{file}", name)};
            }
            if (!from.existsAsFile()) {
                continue;
            }
            if (to.exists() && (!to.existsAsFile() || !sameContents(from, to))) {
                return conflict(to);
            }
            const auto bytes = from.getSize();
            files.push_back({from, to, nullptr, bytes});
            if (!to.exists()) {
                total += bytes;
            }
        }
    }
    const auto available = target.getBytesFreeOnVolume();
    if (available >= 0 && total > available) {
        return {false, TRANS("The selected drive does not have enough free space for the models.")};
    }

    juce::int64 copied = 0;
    for (auto& file: files) {
        if (inShouldCancel()) {
            return {};
        }
        if (file.target.exists()) {
            if (!sameContents(file.source, file.target)) {
                return conflict(file.target);
            }
            continue;
        }
        file.temporary = std::make_unique<juce::TemporaryFile>(file.target, juce::TemporaryFile::useHiddenFile);
        if (!copyToTemporary(file, copied, total, inShouldCancel, inProgress)
            || !sameContents(file.source, file.temporary->getFile())) {
            if (inShouldCancel()) {
                return {};
            }
            return {false, TRANS("Could not copy and verify {file}.").replace("{file}", file.source.getFileName())};
        }
    }
    if (inShouldCancel()) {
        return {};
    }
    inProgress(0.95);

    for (const auto& file: files) {
        // Windows fails this rename if a file appeared at the destination.
        if (file.temporary != nullptr
            && !MoveFileExW(file.temporary->getFile().getFullPathName().toWideCharPointer(),
                           file.target.getFullPathName().toWideCharPointer(), MOVEFILE_WRITE_THROUGH)) {
            return {false, TRANS("Could not move the model into {path}").replace("{path}", target.getFullPathName())};
        }
    }
    const auto settings = NNFileUtils::getModelsDirectoryPreferenceFile();
    if (!NNFileUtils::ensureDirectoryExists(settings.getParentDirectory())
        || !settings.replaceWithText(target.getFullPathName())) {
        return {false, TRANS("Could not save the model folder preference.")};
    }

    bool retainedSource = false;
    for (const auto& file: files) {
        // Recheck before deleting in case a file was changed by something outside NeuralNote.
        if (!sameContents(file.source, file.target) || !file.source.deleteFile()) {
            retainedSource = true;
        }
    }
    inProgress(1.0);
    return {true, retainedSource ? TRANS("Model folder changed. Some files remain in the previous folder.")
                                 : TRANS("Model folder changed.")};
}
}
#endif
