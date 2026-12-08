#pragma once

#include <JuceHeader.h>

namespace nn::localization
{
void initialise();
bool isChinese();
bool prefersChinese();
void setPreferredLanguage(bool inChinese);
}
