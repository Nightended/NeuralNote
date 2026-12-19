# JUCE already uses TRANS for most of its Standalone wrapper. Wrap its few
# hard-coded labels in a build-tree copy of the pinned header.
set(nn_juce_window "juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h")
set(nn_juce_window_source "${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/JUCE/modules/${nn_juce_window}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${nn_juce_window_source}")
file(READ "${nn_juce_window_source}" nn_juce_wrapper)
foreach (nn_label "Options" "Feedback Loop:" "Mute audio input"
        "Audio input is muted to avoid feedback loop" "Unmute Input" "Settings...")
  string(REPLACE "\"${nn_label}\"" "TRANS (\"${nn_label}\")" nn_juce_wrapper "${nn_juce_wrapper}")
endforeach ()
set(nn_juce_overlay "${CMAKE_CURRENT_BINARY_DIR}/nn-juce-overlay")
file(CONFIGURE OUTPUT "${nn_juce_overlay}/${nn_juce_window}" CONTENT "${nn_juce_wrapper}" @ONLY)
target_include_directories(NeuralNote_Standalone BEFORE PRIVATE "${nn_juce_overlay}")
