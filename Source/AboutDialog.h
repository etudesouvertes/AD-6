#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "BrandData.h"
#include "UIComponents.h"
#include "VoiceFile.h"
#include "Lang.h"

// About の画面（エディター全体に重ねて表示）。版・著作権とライセンス（AGPLv3 の「適切な法的告知」）・リンク・音色のフォルダー
class AboutDialog final : public juce::Component
{
public:
    static constexpr const char* kRepoUrl = "https://github.com/etudesouvertes/AD-6";
    static constexpr const char* kLicenseUrl = "https://www.gnu.org/licenses/agpl-3.0.html";

    explicit AboutDialog (juce::AudioProcessor::WrapperType type) : wrapperType (type)
    {
        logo = juce::Drawable::createFromImageData (BrandData::etudesouvertesmarkwhite_svg,
                                                    BrandData::etudesouvertesmarkwhite_svgSize);

        closeButton.setColour (juce::TextButton::buttonColourId, UIColours::panel);
        closeButton.setColour (juce::TextButton::textColourOffId, UIColours::text);
        closeButton.setWantsKeyboardFocus (false);
        closeButton.onClick = [this] { close(); };
        addAndMakeVisible (closeButton);

        for (auto* l : { &repoLink, &licenseLink })
        {
            l->setColour (juce::HyperlinkButton::textColourId, UIColours::modulator);
            l->setFont (uiFont (14.0f, juce::Font::underlined), true);
            l->setWantsKeyboardFocus (false);
            addAndMakeVisible (*l);
        }
        repoLink.setURL (juce::URL (kRepoUrl));
        licenseLink.setURL (juce::URL (kLicenseUrl));

        folderButton.setColour (juce::TextButton::buttonColourId, UIColours::background);
        folderButton.setColour (juce::TextButton::textColourOffId, UIColours::text);
        folderButton.setWantsKeyboardFocus (false);
        folderButton.onClick = [] {
            const auto folder = VoiceFile::defaultFolder();
            if (folder.isDirectory())
                folder.startAsProcess();
        };
        addAndMakeVisible (folderButton);
        applyLanguage();
    }

    void applyLanguage()
    {
        using Lang::tr;
        repoLink.setButtonText (tr ("ソースコード・不具合の報告（GitHub）", "Source code and bug reports (GitHub)"));
        licenseLink.setButtonText (tr ("GNU AGPL v3 の全文", "Full text of the GNU AGPL v3"));
        folderButton.setButtonText (tr ("開く", "Open"));
        resized();
        repaint();
    }

    void open()
    {
        setVisible (true);
        toFront (false);
        repaint();
    }
    void close() { setVisible (false); }

    // 「版 1.1.1（VST3）」の行（確認用ツールからも見る）
    juce::String versionText() const
    {
        auto s = Lang::tr ("版 ", "Version ") + juce::String (JucePlugin_VersionString);
        if (wrapperType != juce::AudioProcessor::wrapperType_Undefined)
            s << "  (" << juce::AudioProcessor::getWrapperTypeDescription (wrapperType) << ")";
        return s;
    }
    bool hasLogo() const { return logo != nullptr; }

    void paint (juce::Graphics& g) override
    {
        using namespace UIColours;
        g.fillAll (juce::Colours::black.withAlpha (0.55f));
        const auto box = boxBounds().toFloat();
        g.setColour (panel);
        g.fillRoundedRectangle (box, 8.0f);
        g.setColour (panelEdge);
        g.drawRoundedRectangle (box.reduced (0.5f), 8.0f, 1.0f);

        auto r = boxBounds().reduced (20, 16);
        auto head = r.removeFromTop (64);
        if (logo != nullptr)
            logo->drawWithin (g, head.removeFromLeft (64).toFloat(), juce::RectanglePlacement::centred, 1.0f);
        head.removeFromLeft (14);
        g.setColour (carrier);
        g.setFont (uiFont (24.0f, juce::Font::bold));
        g.drawText ("AD-6", head.removeFromTop (30), juce::Justification::bottomLeft);
        g.setColour (text);
        g.setFont (uiFont (13.0f));
        g.drawText (versionText(), head.removeFromTop (18), juce::Justification::centredLeft);
        g.setColour (textDim);
        g.setFont (uiFont (12.0f));
        g.drawText (Lang::tr ("Bimetal 音源の 6 オペレーター FM シンセサイザー", "Six-operator FM synthesizer with the Bimetal engine"),
                    head, juce::Justification::centredLeft);

        g.setColour (text);
        g.setFont (uiFont (13.0f));
        for (const auto& [area, s, dim] : lines)
        {
            g.setColour (dim ? textDim : text);
            g.drawFittedText (s, area, juce::Justification::topLeft, 4, 1.0f);
        }
    }

    void resized() override
    {
        using Lang::tr;
        auto box = boxBounds();
        closeButton.setBounds (box.getRight() - 8 - 26, box.getY() + 8, 26, 24);

        auto r = box.reduced (20, 16);
        r.removeFromTop (64 + 14);
        lines.clear();
        auto addLines = [&] (const juce::String& s, int h, bool dim = false)
        {
            lines.push_back ({ r.removeFromTop (h), s, dim });
            r.removeFromTop (6);
        };
        addLines (juce::String::fromUTF8 ("© 2026 Études ouvertes"), 18);
        addLines (tr ("このプログラムはフリーソフトウェアです。GNU Affero General Public License v3 の条件のもとで、"
                      "再配布や改変ができます。このプログラムは無保証です。",
                      "This program is free software: you can redistribute it and/or modify it under the terms of "
                      "the GNU Affero General Public License v3. It comes with ABSOLUTELY NO WARRANTY."),
                  36);
        repoLink.setBounds (r.removeFromTop (20).withWidth (r.getWidth()));
        licenseLink.setBounds (r.removeFromTop (20).withWidth (r.getWidth()));
        repoLink.changeWidthToFitText();
        licenseLink.changeWidthToFitText();
        r.removeFromTop (8);
        addLines (tr ("使っている部品: ", "Components: ") + juce::SystemStats::getJUCEVersion().replace ("JUCE v", "JUCE ")
                      + tr ("（AGPLv3）、VST3 SDK（MIT）。詳しくは同梱の THIRD-PARTY.txt",
                            " (AGPLv3), VST3 SDK (MIT). See THIRD-PARTY.txt in the package"),
                  18, true);
        addLines (tr ("Études ouvertes のロゴは AGPLv3 の対象外です。", "The Études ouvertes logo is not covered by the AGPLv3."),
                  18, true);
        r.removeFromTop (4);
        auto folderRow = r.removeFromTop (24);
        folderButton.setBounds (folderRow.removeFromRight (64));
        folderRow.removeFromRight (8);
        lines.push_back ({ folderRow.withTrimmedTop (4), tr ("音色のフォルダー: ", "Voice folder: ") + VoiceFile::displayPath (VoiceFile::defaultFolder()), true });
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! boxBounds().contains (e.getPosition()))
            close();  // 枠の外をクリックしたら閉じる
    }

private:
    juce::AudioProcessor::WrapperType wrapperType;
    std::unique_ptr<juce::Drawable> logo;
    juce::TextButton closeButton { juce::String::fromUTF8 ("×") }, folderButton;
    juce::HyperlinkButton repoLink, licenseLink;
    struct Line
    {
        juce::Rectangle<int> area;
        juce::String text;
        bool dim;
    };
    std::vector<Line> lines;

    juce::Rectangle<int> boxBounds() const { return getLocalBounds().withSizeKeepingCentre (560, 336); }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AboutDialog)
};
