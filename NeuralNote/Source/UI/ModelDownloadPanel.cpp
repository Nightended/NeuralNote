//
// Created by Damien Ronssin on 12.09.26.
//

#include "ModelDownloadPanel.h"

#include "ModelDirectoryMigration.h"
#include "NeuralNoteTooltips.h"
#include "NNFileUtils.h"
#include "NnFonts.h"
#include "NnGlobalSettings.h"
#include "NnIcons.h"
#include "NnLook.h"
#include "PluginProcessor.h"

namespace
{
constexpr int PANEL_WIDTH = 440;
constexpr float PANEL_CORNER = 8.0f;

// Header, rows' contents and footer all start here, so they share one left edge.
constexpr int CONTENT_X = 20;

constexpr int PAD_TOP = 16;
constexpr int PAD_BOTTOM = 14;
constexpr int TITLE_HEIGHT = 18;
constexpr int SUBTITLE_HEIGHT = 16;
constexpr int HEADER_GAP = 10;

// A row's background reaches closer to the panel's edge than its contents do.
constexpr int ROW_INSET_X = 10;
constexpr int ROW_HEIGHT = 46;
constexpr int ROW_GAP = 2;
constexpr float ROW_CORNER = 6.0f;
constexpr int ROW_NAME_TOP = 8;
constexpr int ROW_META_TOP = 26;
constexpr int ROW_LINE_HEIGHT = 14;
constexpr int CHECKBOX_GAP = 12;

// Wide enough for a progress bar, its percentage and the cross, and every other control is
// right-aligned in the same column.
constexpr int CONTROL_COLUMN_WIDTH = 172;
constexpr int CONTROL_GAP = 10;
constexpr int PERCENT_WIDTH = 32;

constexpr int FOOTER_GAP = 10;
constexpr int BUTTON_HEIGHT = 26;
#if NEURALNOTE_ZHCN_STANDALONE
constexpr int FOLDER_PATH_HEIGHT = 20;
#endif
constexpr float ICON_SIZE = 13.0f;
constexpr float BAR_CORNER = 2.0f;
constexpr int POLL_HZ = 10;

constexpr auto VERIFYING_CAPTION = "VERIFYING";
constexpr float CAPTION_TRACKING = 0.06f;

#if NEURALNOTE_ZHCN_STANDALONE
class FolderMoveWindow final : public juce::ThreadWithProgressWindow
{
public:
    FolderMoveWindow(const juce::File& inFolder, juce::Component* inParent,
                     std::function<void(ModelDirectoryMigration::Result)> inFinished)
        : juce::ThreadWithProgressWindow(TRANS("Moving models"), true, true, -1, TRANS("Cancel"), inParent)
        , folder(inFolder)
        , finished(std::move(inFinished))
    {
        setProgress(0.0);
    }

    ~FolderMoveWindow() override { stopThread(-1); }

    void run() override
    {
        result = ModelDirectoryMigration::moveTo(folder, [this] { return threadShouldExit(); },
                                                  [this](double progress) { setProgress(progress); });
    }

    void threadComplete(bool) override
    {
        auto callback = std::move(finished);
        callback(std::move(result));
    }

private:
    juce::File folder;
    ModelDirectoryMigration::Result result;
    std::function<void(ModelDirectoryMigration::Result)> finished;
};
#endif

/** Relative to the other sizes: they are the same model at three scales. */
juce::String hintFor(ModelSize inModelSize)
{
    switch (inModelSize) {
        case ModelSize::Small:
            return TRANS("Fastest");
        case ModelSize::Medium:
            return TRANS("Recommended");
        case ModelSize::Large:
            return TRANS("Largest, slowest");
    }

    return {};
}

int percentOf(const ModelDownloader::Status& inStatus)
{
    return juce::roundToInt(100.0f * inStatus.getProgress());
}

/** e.g. "618 MB", "2.7 GB". */
juce::String formatSize(juce::int64 inNumBytes)
{
    if (inNumBytes >= 1'000'000'000) {
        return juce::String(static_cast<double>(inNumBytes) / 1.0e9, 1) + " GB";
    }

    return juce::String(juce::roundToInt(static_cast<double>(inNumBytes) / 1.0e6)) + " MB";
}

/** A row's contents: its background minus the inset that lines them up with the header. */
juce::Rectangle<int> contentOf(juce::Rectangle<int> inRowBounds)
{
    return inRowBounds.reduced(CONTENT_X - ROW_INSET_X, 0);
}
} // namespace

ModelDownloadPanel::Row::Row(ModelSize inModelSize)
    : modelSize(inModelSize)
    , downloadButton("DownloadModel")
    , cancelButton("StopModelDownload")
{
}

ModelDownloadPanel::ModelDownloadPanel(NeuralNoteAudioProcessor& inProcessor)
    : mProcessor(inProcessor)
{
    for (const ModelSize size: ALL_MODEL_SIZES) {
        auto row = std::make_unique<Row>(size);

        // The Transcribe button's colours: it is the same call to action, one step earlier.
        row->downloadButton.setIcon(nn::icons::downloadStroked, NnFlatButton::IconStyle::stroked, ICON_SIZE);
        row->downloadButton.setPadding(10, 12, 7);
        row->downloadButton.setCornerRadius(static_cast<float>(nn::metrics::controlCorner));
        row->downloadButton.setColour(NnFlatButton::backgroundColourId, nn::colours::ctaFill());
        row->downloadButton.setColour(NnFlatButton::outlineColourId, nn::colours::ctaBorder);
        row->downloadButton.setColour(NnFlatButton::iconColourId, nn::colours::ctaText);
        row->downloadButton.setColour(NnFlatButton::textColourId, nn::colours::ctaText);
        row->downloadButton.setWantsKeyboardFocus(false);
        row->downloadButton.onClick = [this, size] {
            mProcessor.getModelDownloader().start(size);
            timerCallback();
        };
        addChildComponent(row->downloadButton);

        row->cancelButton.setIcon(
            nn::icons::crossStroked, NnFlatButton::IconStyle::stroked, nn::metrics::cancelGlyphSize);
        row->cancelButton.setCornerRadius(4.0f);
        row->cancelButton.setTooltip(NeuralNoteTooltips::stop_model_download());
        row->cancelButton.setWantsKeyboardFocus(false);
        row->cancelButton.onClick = [this, size] { mProcessor.getModelDownloader().cancel(size); };
        addChildComponent(row->cancelButton);

        mRows[static_cast<size_t>(size)] = std::move(row);
    }

    mCloseButton.setIcon(nn::icons::crossStroked, NnFlatButton::IconStyle::stroked, nn::metrics::cancelGlyphSize);
    mCloseButton.setCornerRadius(4.0f);
    mCloseButton.setTooltip(TRANS("Close"));
    mCloseButton.setWantsKeyboardFocus(false);
    mCloseButton.onClick = [this] {
        if (onCloseRequested != nullptr) {
            onCloseRequested();
        }
    };
    addAndMakeVisible(mCloseButton);

    const auto styleFolderButton = [this](NnFlatButton& button, const juce::String& text) {
        button.setIcon(nn::icons::folderStroked, NnFlatButton::IconStyle::stroked, ICON_SIZE);
        button.setLabel(text, nn::fonts::buttonLabel());
        button.setPadding(10, 12, 7);
        button.setCornerRadius(static_cast<float>(nn::metrics::controlCorner));
        button.setColour(NnFlatButton::backgroundColourId, nn::colours::popupRowHover);
        button.setColour(NnFlatButton::outlineColourId, nn::colours::popupBorder);
        button.setColour(NnFlatButton::iconColourId, nn::colours::textIcon);
        button.setColour(NnFlatButton::textColourId, nn::colours::textButton);
        button.setWantsKeyboardFocus(false);
        addAndMakeVisible(button);
    };
    styleFolderButton(mOpenFolderButton, TRANS("Open models folder"));
    mOpenFolderButton.onClick = [] {
        // Show the destination of a redirected model directory in the file manager.
        NNFileUtils::openDirectory(NNFileUtils::getModelsDirectory().getLinkedTarget());
    };

#if NEURALNOTE_ZHCN_STANDALONE
    styleFolderButton(mChangeFolderButton, TRANS("Change model folder..."));
    mChangeFolderButton.onClick = [this] { _chooseModelFolder(); };
    mFolderPathLabel.setFont(nn::fonts::meta());
    mFolderPathLabel.setBorderSize(juce::BorderSize<int>());
    mFolderPathLabel.setColour(juce::Label::textColourId, nn::colours::textLabel);
    addAndMakeVisible(mFolderPathLabel);
#endif

    mHasInstalledModel = NNFileUtils::isAnyModelInstalled();
    _updateRows(true);
    timerCallback();

    // Also while hidden: noticing the last checkpoint disappear is what brings the panel back.
    startTimerHz(POLL_HZ);
}

int ModelDownloadPanel::getIdealWidth()
{
    return PANEL_WIDTH;
}

int ModelDownloadPanel::getIdealHeight()
{
    const int num_rows = static_cast<int>(ALL_MODEL_SIZES.size());

    const int contentHeight = PAD_TOP + TITLE_HEIGHT + SUBTITLE_HEIGHT + HEADER_GAP + num_rows * ROW_HEIGHT
                              + (num_rows - 1) * ROW_GAP + FOOTER_GAP + BUTTON_HEIGHT + PAD_BOTTOM;
#if NEURALNOTE_ZHCN_STANDALONE
    return contentHeight + FOLDER_PATH_HEIGHT;
#else
    return contentHeight;
#endif
}

void ModelDownloadPanel::setCloseButtonVisible(bool inVisible)
{
    mCloseButton.setVisible(inVisible);
}

void ModelDownloadPanel::timerCallback()
{
    const bool has_installed_model = NNFileUtils::isAnyModelInstalled();
    const bool installed_changed = has_installed_model != mHasInstalledModel;
    mHasInstalledModel = has_installed_model;

    // The title follows whether anything is installed, so that alone is worth a repaint.
    if (_updateRows(false) || installed_changed) {
        repaint();
    }

#if NEURALNOTE_ZHCN_STANDALONE
    const auto path = NNFileUtils::getModelsDirectory();
    if (path != mDisplayedFolder) {
        mDisplayedFolder = path;
        const auto actualPath = path.getLinkedTarget().getFullPathName();
        mFolderPathLabel.setText(actualPath, juce::dontSendNotification);
        mFolderPathLabel.setTooltip(actualPath);
    }
#endif

    if (installed_changed && onInstalledModelsChanged != nullptr) {
        onInstalledModelsChanged();
    }
}

#if NEURALNOTE_ZHCN_STANDALONE
void ModelDownloadPanel::_chooseModelFolder()
{
    if (mFolderMove) {
        return;
    }
    const auto current = NNFileUtils::getModelsDirectory().getLinkedTarget();
    mFolderChooser = std::make_unique<juce::FileChooser>(TRANS("Choose a model folder"), current, juce::String(),
                                                        true, false, this);
    mFolderChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
        [safe = juce::Component::SafePointer<ModelDownloadPanel>(this)](const juce::FileChooser& chooser) {
            if (safe == nullptr || chooser.getResults().isEmpty()) {
                return;
            }
            const auto folder = chooser.getResult().getLinkedTarget();
            const auto previous = NNFileUtils::getModelsDirectory().getLinkedTarget();
            if (folder == previous) {
                return;
            }
            const auto options = juce::MessageBoxOptions()
                .withTitle(TRANS("Change model folder"))
                .withMessage(TRANS("Move downloaded models to this folder?\n\n{path}")
                                 .replace("{path}", folder.getFullPathName()))
                .withButton(TRANS("Cancel"))
                .withButton(TRANS("Move models"))
                .withAssociatedComponent(safe.getComponent());
            juce::NativeMessageBox::showAsync(options, [safe, folder](int button) {
                if (safe != nullptr && button == 1) {
                    safe->_moveModelFolder(folder);
                }
            });
        });
}

void ModelDownloadPanel::_moveModelFolder(const juce::File& inFolder)
{
    if (mFolderMove) {
        return;
    }
    if (mProcessor.getState() == Processing) {
        juce::NativeMessageBox::showMessageBoxAsync(juce::MessageBoxIconType::NoIcon, TRANS("Change model folder"),
            TRANS("Wait for the current transcription to finish before moving models."), this);
        return;
    }
    mFolderMove = std::make_unique<FolderMoveWindow>(inFolder, this,
        [this](ModelDirectoryMigration::Result result) {
            mFolderMove.reset();
            timerCallback();
            if (result.message.isNotEmpty()) {
                juce::NativeMessageBox::showMessageBoxAsync(juce::MessageBoxIconType::NoIcon,
                    TRANS("Change model folder"), result.message, this);
            }
        });
    mFolderMove->launchThread();
}
#endif

bool ModelDownloadPanel::_updateRows(bool inForce)
{
    bool changed = inForce;
    const std::optional<ModelSize> in_use = NNFileUtils::getInstalledModelSize(NnGlobalSettings::getModelSize());

    for (auto& row: mRows) {
        ModelDownloader::Status status = mProcessor.getModelDownloader().getStatus(row->modelSize);
        const bool is_installed = NNFileUtils::isModelInstalled(row->modelSize);
        const bool is_in_use = in_use == row->modelSize;
        const ModelDownloader::Status& shown = row->status;

        changed = changed || is_installed != row->isInstalled || is_in_use != row->isInUse
                  || status.phase != shown.phase || percentOf(status) != percentOf(shown)
                  || (status.downloadedBytes > 0) != (shown.downloadedBytes > 0)
                  || status.errorMessage != shown.errorMessage;

        row->status = std::move(status);
        row->isInstalled = is_installed;
        row->isInUse = is_in_use;
    }

    if (!changed) {
        return false;
    }

    for (auto& row: mRows) {
        const ModelDownloader::Status& status = row->status;

        row->downloadButton.setLabel(status.phase == ModelDownloader::Phase::Failed ? TRANS("Retry")
                                     : status.downloadedBytes > 0                   ? TRANS("Resume")
                                                                                    : TRANS("Download"),
                                     nn::fonts::buttonLabel());
        row->downloadButton.setTooltip(status.errorMessage);
        row->downloadButton.setVisible(!row->isInstalled && !status.isBusy());
        row->cancelButton.setVisible(!row->isInstalled && status.phase == ModelDownloader::Phase::Downloading);
    }

    // A relabelled button is a resized one.
    resized();
    return true;
}

void ModelDownloadPanel::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop(PAD_TOP);

    mCloseButton.setBounds(area.withHeight(TITLE_HEIGHT)
                               .withTrimmedRight(CONTENT_X)
                               .removeFromRight(nn::metrics::cancelHitSize)
                               .withSizeKeepingCentre(nn::metrics::cancelHitSize, nn::metrics::cancelHitSize));

    area.removeFromTop(TITLE_HEIGHT + SUBTITLE_HEIGHT + HEADER_GAP);

    for (auto& row: mRows) {
        row->bounds = area.removeFromTop(ROW_HEIGHT).reduced(ROW_INSET_X, 0);
        area.removeFromTop(ROW_GAP);

        auto column = contentOf(row->bounds).removeFromRight(CONTROL_COLUMN_WIDTH);

        const int button_width = row->downloadButton.getIdealWidth();
        row->downloadButton.setBounds(
            column.withLeft(column.getRight() - button_width).withSizeKeepingCentre(button_width, BUTTON_HEIGHT));

        row->cancelButton.setBounds(column.withLeft(column.getRight() - nn::metrics::cancelHitSize)
                                        .withSizeKeepingCentre(nn::metrics::cancelHitSize, nn::metrics::cancelHitSize));
    }

    area.removeFromTop(FOOTER_GAP - ROW_GAP);

#if NEURALNOTE_ZHCN_STANDALONE
    mFolderPathLabel.setBounds(area.removeFromTop(FOLDER_PATH_HEIGHT).reduced(CONTENT_X, 0));
#endif
    auto actions = area.removeFromTop(BUTTON_HEIGHT).reduced(CONTENT_X, 0);
    mOpenFolderButton.setBounds(actions.removeFromLeft(mOpenFolderButton.getIdealWidth()));
#if NEURALNOTE_ZHCN_STANDALONE
    actions.removeFromLeft(CONTROL_GAP);
    mChangeFolderButton.setBounds(actions.removeFromLeft(mChangeFolderButton.getIdealWidth()));
#endif
}

void ModelDownloadPanel::paint(juce::Graphics& g)
{
    const auto surface = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(nn::colours::popupBg);
    g.fillRoundedRectangle(surface, PANEL_CORNER);
    g.setColour(nn::colours::popupBorder);
    g.drawRoundedRectangle(surface, PANEL_CORNER, 1.0f);

    auto header = getLocalBounds().reduced(CONTENT_X, 0);
    header.removeFromTop(PAD_TOP);

    g.setColour(nn::colours::textPrimary);
    g.setFont(nn::fonts::filename());
    g.drawText(mHasInstalledModel ? TRANS("Transcription model") : TRANS("No transcription model installed"),
               header.removeFromTop(TITLE_HEIGHT).withTrimmedRight(nn::metrics::cancelHitSize + CONTROL_GAP),
               juce::Justification::centredLeft,
               true);

    g.setColour(nn::colours::textLabel);
    g.setFont(nn::fonts::menuItem());
    g.drawText(mHasInstalledModel ? TRANS("Tick the model to transcribe with.") : TRANS("Download a model to start transcribing."),
               header.removeFromTop(SUBTITLE_HEIGHT),
               juce::Justification::centredLeft,
               true);

    for (int i = 0; i < static_cast<int>(mRows.size()); i++) {
        const Row& row = *mRows[static_cast<size_t>(i)];
        const ModelDownloader::Status& status = row.status;

        if (row.isInUse) {
            g.setColour(nn::colours::accentFillActive());
            g.fillRoundedRectangle(row.bounds.toFloat(), ROW_CORNER);
        } else if (row.isInstalled && i == mHoveredRow) {
            g.setColour(nn::colours::popupRowHover);
            g.fillRoundedRectangle(row.bounds.toFloat(), ROW_CORNER);
        }

        auto content = contentOf(row.bounds);

        nn::drawCheckbox(g,
                         content.removeFromLeft(nn::metrics::checkboxSize),
                         row.isInUse,
                         row.isInstalled ? 1.0f : nn::DISABLED_ALPHA);
        content.removeFromLeft(CHECKBOX_GAP);

        // What the controls on the right leave for the name and the line under it.
        auto column = content;
        column.removeFromLeft(content.getWidth() - CONTROL_COLUMN_WIDTH);
        auto text = content;

        if (row.isInstalled) {
            // Nothing on the right: the whole row is the control.
        } else if (status.phase == ModelDownloader::Phase::Downloading) {
            text.setRight(column.getX() - CONTROL_GAP);

            column.removeFromRight(nn::metrics::cancelHitSize + CONTROL_GAP);

            g.setColour(nn::colours::progressText);
            g.setFont(nn::fonts::statusBar());
            g.drawText(juce::String(percentOf(status)) + "%",
                       column.removeFromRight(PERCENT_WIDTH),
                       juce::Justification::centredRight);

            column.removeFromRight(CONTROL_GAP);

            const auto bar = column.withSizeKeepingCentre(column.getWidth(), nn::metrics::progressBarHeight).toFloat();

            g.setColour(nn::colours::progressTrack);
            g.fillRoundedRectangle(bar, BAR_CORNER);

            const float filled = bar.getWidth() * status.getProgress();

            if (filled > 0.0f) {
                g.setColour(nn::colours::progressFill);
                g.fillRoundedRectangle(bar.withWidth(std::max(filled, 2.0f * BAR_CORNER)), BAR_CORNER);
            }
        } else if (status.phase == ModelDownloader::Phase::Verifying) {
            text.setRight(column.getX() - CONTROL_GAP);

            g.setColour(nn::colours::progressText);
            nn::drawTrackedText(g,
                                TRANS(VERIFYING_CAPTION),
                                nn::fonts::statusBar(),
                                column.toFloat(),
                                juce::Justification::centredRight,
                                CAPTION_TRACKING);
        } else {
            // Up to the button rather than the column, so an error message gets what room there is.
            text.setRight(row.downloadButton.getX() - CONTROL_GAP);
        }

        g.setColour(row.isInUse       ? nn::colours::popupItemTicked
                    : row.isInstalled ? nn::colours::popupItem
                                      : nn::colours::textLabel);
        g.setFont(row.isInUse ? nn::fonts::menuItemTicked() : nn::fonts::instrumentName());
        g.drawText(TRANS(modelSizeToDisplayName(row.modelSize)),
                   text.withTrimmedTop(ROW_NAME_TOP).withHeight(ROW_LINE_HEIGHT),
                   juce::Justification::centredLeft,
                   true);

        const bool failed = !row.isInstalled && status.phase == ModelDownloader::Phase::Failed;
        const bool busy = !row.isInstalled && status.isBusy();
        const juce::String separator = "  " + nn::separatorDot() + "  ";

        const juce::String meta = failed ? status.errorMessage
                                  : busy ? TRANS("{received} of {total}")
                                               .replace("{received}", formatSize(status.downloadedBytes))
                                               .replace("{total}", formatSize(status.totalBytes))
                                         : formatSize(status.totalBytes) + separator + hintFor(row.modelSize);

        g.setColour(failed ? nn::colours::warn : nn::colours::textFaint);
        g.setFont(nn::fonts::meta());
        g.drawText(meta,
                   text.withTrimmedTop(ROW_META_TOP).withHeight(ROW_LINE_HEIGHT),
                   juce::Justification::centredLeft,
                   true);
    }
}

int ModelDownloadPanel::_rowAt(juce::Point<int> inPosition) const
{
    for (int i = 0; i < static_cast<int>(mRows.size()); i++) {
        if (mRows[static_cast<size_t>(i)]->bounds.contains(inPosition)) {
            return i;
        }
    }

    return -1;
}

void ModelDownloadPanel::mouseMove(const juce::MouseEvent& inEvent)
{
    const int hovered = _rowAt(inEvent.getPosition());
    const bool can_pick = hovered >= 0 && mRows[static_cast<size_t>(hovered)]->isInstalled;

    setMouseCursor(can_pick ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);

    if (hovered != mHoveredRow) {
        mHoveredRow = hovered;
        repaint();
    }
}

void ModelDownloadPanel::mouseExit(const juce::MouseEvent&)
{
    if (mHoveredRow != -1) {
        mHoveredRow = -1;
        repaint();
    }
}

void ModelDownloadPanel::mouseUp(const juce::MouseEvent& inEvent)
{
    const int clicked = _rowAt(inEvent.getPosition());

    if (!inEvent.mouseWasClicked() || clicked < 0) {
        return;
    }

    const Row& row = *mRows[static_cast<size_t>(clicked)];

    if (row.isInstalled && !row.isInUse) {
        NnGlobalSettings::setModelSize(row.modelSize);
        timerCallback();
    }
}
