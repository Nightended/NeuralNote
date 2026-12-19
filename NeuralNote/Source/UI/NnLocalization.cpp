#include "NnLocalization.h"

#if NEURALNOTE_ZHCN_STANDALONE
#include "BinaryData.h"
#include "NNFileUtils.h"
#include "NnFonts.h"
#endif

namespace nn::localization
{
#if NEURALNOTE_ZHCN_STANDALONE
namespace
{
bool chinese = false;

juce::File languageFile()
{
    return NNFileUtils::getNeuralNoteDirectory().getChildFile("language.txt");
}
}
#endif

void initialise()
{
#if NEURALNOTE_ZHCN_STANDALONE
    // Set the mapping before JUCE creates the editor, window and device controls.
    static const bool initialised = [] {
        chinese = prefersChinese();
        if (chinese) {
            const auto catalogue = juce::String::fromUTF8(BinaryData::zhCN_txt, BinaryData::zhCN_txtSize);
            juce::LocalisedStrings::setCurrentMappings(new juce::LocalisedStrings(catalogue, false));
            nn::fonts::initialiseChineseDefault();
        }
        return true;
    }();
    juce::ignoreUnused(initialised);
#endif
}

bool isChinese()
{
#if NEURALNOTE_ZHCN_STANDALONE
    return chinese;
#else
    return false;
#endif
}

bool prefersChinese()
{
#if NEURALNOTE_ZHCN_STANDALONE
    return languageFile().loadFileAsString().trim() != "en";
#else
    return false;
#endif
}

void setPreferredLanguage(bool inChinese)
{
#if NEURALNOTE_ZHCN_STANDALONE
    const auto file = languageFile();
    const bool saved = file.getParentDirectory().createDirectory().wasOk()
                       && file.replaceWithText(inChinese ? "zh-CN" : "en");
    juce::NativeMessageBox::showMessageBoxAsync(juce::MessageBoxIconType::NoIcon,
        TRANS("Language"),
        saved ? TRANS("Restart NeuralNote to apply the language. Save any work you want to keep first.")
              : TRANS("Could not save the language preference."));
#else
    juce::ignoreUnused(inChinese);
#endif
}
}
