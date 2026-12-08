//
// Created by Damien Ronssin on 01/12/2024.
//

#ifndef NEURALNOTETOOLTIPS_H
#define NEURALNOTETOOLTIPS_H

#include <JuceHeader.h>

namespace NeuralNoteTooltips
{
// Controls

inline String record() { return TRANS("Record | r"); }

inline String clear() { return TRANS("Clear transcription, then audio | Shift + Backspace\nDiscards a running transcription"); }

inline String play_pause() { return TRANS("Play / Pause | Space"); }

inline String back() { return TRANS("Go to start | Shift + Space"); }

inline String center() { return TRANS("Center playhead | c"); }

inline String loop() { return TRANS("Loop | l"); }

inline String settings() { return TRANS("Settings"); }

inline String mute() { return TRANS("Mute / Unmute input | m"); }

inline String pause_transcription() { return TRANS("Pause transcription. What is transcribed so far is kept"); }

inline String resume_transcription() { return TRANS("Resume transcription"); }

inline String model() { return TRANS("Choose the transcription model, or download another"); }

inline String stop_model_download() { return TRANS("Stop the download. Starting it again resumes where it stopped"); }

inline String transcribe() { return TRANS("Transcribe the loaded audio"); }

inline String load_audio() { return TRANS("Load an audio file"); }

inline String add_instrument() { return TRANS("Restrict the transcription to chosen instruments"); }

inline String export_tempo() { return TRANS("Set export tempo for midi file"); }

inline String source_audio_level() { return TRANS("Set source audio level"); }

inline String internal_synth_level() { return TRANS("Set internal synth level"); }

} // namespace NeuralNoteTooltips

#endif //NEURALNOTETOOLTIPS_H
