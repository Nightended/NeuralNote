// Run with NEURALNOTE_ZHCN_DATA_DIR set to an isolated directory.
// Optional use: place test.wav and a verified small model under that directory.
#include "PluginEditor.h"
#include "ComputeDevices.h"
#include "MidiFileWriter.h"
#include "NNFileUtils.h"
#include "NnLocalization.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

class ZhcnSmokeApp final : public juce::JUCEApplication, private juce::Timer
{
public:
    const juce::String getApplicationName() override { return "NeuralNote zh-CN smoke test"; }
    const juce::String getApplicationVersion() override { return "2.2.1"; }

    void initialise(const juce::String&) override
    {
        const auto path = juce::SystemStats::getEnvironmentVariable("NEURALNOTE_ZHCN_DATA_DIR", {});
        if (!juce::File::isAbsolutePath(path) || NNFileUtils::getNeuralNoteDirectory().getFullPathName() != path) {
            setApplicationReturnValue(2);
            quit();
            return;
        }
        data = juce::File(path);
        processor.reset(static_cast<NeuralNoteAudioProcessor*>(createPluginFilter()));
        report("Language: " + juce::String(nn::localization::isChinese() ? "zh-CN" : "en"));
        if ((TRANS("Load audio file") == "Load audio file") == nn::localization::isChinese()) {
            finish("FAIL: UI translation was not loaded", false);
            return;
        }

        processor->prepareToPlay(48000.0, 512);
        editor.reset(static_cast<NeuralNoteEditor*>(processor->createEditorAndMakeActive()));
        started = juce::Time::getMillisecondCounterHiRes();
        startTimer(100);
    }

    void shutdown() override
    {
        editor.reset();
        processor.reset();
    }

private:
    void report(const juce::String& message)
    {
        data.getChildFile("smoke.txt").appendText(message + "\n");
    }

    void finish(const juce::String& message, bool success)
    {
        report(message);
        stopTimer();
        setApplicationReturnValue(success ? 0 : 1);
        quit();
    }

    bool snapshot(const char* name)
    {
        const auto file = data.getChildFile(name);
        if (file.existsAsFile() && !file.deleteFile()) {
            return false;
        }
        juce::FileOutputStream stream(file);
        const auto frame = editor->getMainView()->createComponentSnapshot(editor->getMainView()->getLocalBounds());
        return stream.openedOk() && juce::PNGImageFormat().writeImageToStream(frame, stream);
    }

    void timerCallback() override
    {
        if (juce::Time::getMillisecondCounterHiRes() - started > 240000.0) {
            finish("FAIL: timed out", false);
            return;
        }
        if (!transcribing) {
            const auto* devices = ComputeDevices::tryGet();
            if (devices == nullptr) {
                return;
            }
            if (!snapshot("initial.png")) {
                finish("FAIL: could not capture the initial interface", false);
                return;
            }
            const auto input = data.getChildFile("test.wav");
            if (!input.existsAsFile()) {
                finish("PASS: launched editor and rendered the initial interface", true);
                return;
            }

            const auto gpu = std::find_if(devices->begin(), devices->end(), [](const msl::Device& device) {
                return device.backend == "Vulkan" && device.name.find("NVIDIA") != std::string::npos;
            });
            if (gpu == devices->end()) {
                finish("FAIL: did not find the NVIDIA Vulkan test device", false);
                return;
            }
            NnGlobalSettings::setComputeDevice(ComputeDevices::choiceFor(
                *devices, static_cast<std::size_t>(std::distance(devices->begin(), gpu))));
            const auto checkpoint = NNFileUtils::getInstalledModelSize(ModelSize::Small);
            if (!checkpoint.has_value() || !processor->getSourceAudioManager()->onFileDrop(input.getFullPathName())) {
                finish("FAIL: could not find model or load test audio", false);
                return;
            }
            if (!verifyPlayback()) {
                finish("FAIL: playback did not advance the playhead and produce audio", false);
                return;
            }
            report("PASS: WAV import and playback audio callbacks");
            transcribing = true;
            processor->getTranscriptionManager()->startTranscription();
            return;
        }

        if (processor->getState() == Processing) {
            return;
        }
        const auto& notes = processor->getTranscriptionManager()->getNoteEventVector();
        if (processor->getState() != PopulatedAudioAndMidiRegions || notes.empty()) {
            finish("FAIL: transcription did not produce notes", false);
            return;
        }
        report("PASS: transcription generated " + juce::String(notes.size()) + " notes");

        const auto output = data.getChildFile("transcription.mid");
        const auto offset = processor->getSourceAudioManager()->getExportStartOffsetSeconds();
        if (!MidiFileWriter().writeMidiFile(notes, output, 120.0, offset, MidiOverflowMode::ReuseChannels)) {
            finish("FAIL: MIDI export failed", false);
            return;
        }
        juce::FileInputStream stream(output);
        juce::MidiFile parsed;
        if (!parsed.readFrom(stream) || parsed.getNumTracks() < 1 || !snapshot("transcribed.png")) {
            finish("FAIL: invalid MIDI output or transcription screenshot", false);
            return;
        }
        finish("PASS: MIDI export parsed successfully", true);
    }

    bool verifyPlayback()
    {
        juce::AudioBuffer<float> buffer(2, 512);
        juce::MidiBuffer midi;
        auto* player = processor->getPlayer();
        player->setPlayingState(true);
        float peak = 0.0f;
        for (int i = 0; i < 96; ++i) {
            buffer.clear();
            midi.clear();
            processor->processBlock(buffer, midi);
            peak = std::max(peak, buffer.getMagnitude(0, buffer.getNumSamples()));
        }
        const auto time = player->getPlayheadPositionSeconds();
        player->returnToStart();
        return peak > 0.0f && time > 0.5;
    }

    juce::File data;
    std::unique_ptr<NeuralNoteAudioProcessor> processor;
    std::unique_ptr<NeuralNoteEditor> editor;
    double started = 0.0;
    bool transcribing = false;
};

JUCE_CREATE_APPLICATION_DEFINE(ZhcnSmokeApp)
JUCE_MAIN_FUNCTION_DEFINITION
