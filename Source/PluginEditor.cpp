#include "PluginEditor.h"

using namespace juce;

//==============================================================================
RessacLook::RessacLook()
{
    setColour (ResizableWindow::backgroundColourId, look::bg);
    setColour (Label::textColourId, look::text);
    setColour (TextButton::buttonColourId, look::panel);
    setColour (TextButton::buttonOnColourId, look::accentA);
    setColour (TextButton::textColourOffId, look::text);
    setColour (TextButton::textColourOnId, look::bg);
    setColour (ComboBox::backgroundColourId, look::panel);
    setColour (ComboBox::outlineColourId, look::outline);
    setColour (ComboBox::textColourId, look::text);
    setColour (ComboBox::arrowColourId, look::dim);
    setColour (PopupMenu::backgroundColourId, look::panel);
    setColour (PopupMenu::textColourId, look::text);
    setColour (PopupMenu::highlightedBackgroundColourId, look::accentB.withAlpha (0.35f));
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (Slider::textBoxTextColourId, look::text);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Slider::textBoxHighlightColourId, look::accentB.withAlpha (0.4f));
    setColour (TextEditor::backgroundColourId, look::bg);
    setColour (TextEditor::textColourId, look::text);
    setColour (TextEditor::outlineColourId, look::outline);
    setColour (AlertWindow::backgroundColourId, look::panel);
    setColour (AlertWindow::textColourId, look::text);
    setColour (AlertWindow::outlineColourId, look::outline);
}

void RessacLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s)
{
    const auto area = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (5.0f);
    const float radius = jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto c = area.getCentre();
    const float angle = a0 + pos * (a1 - a0);
    const float alpha = s.isEnabled() ? 1.0f : 0.3f;

    Path track; track.addCentredArc (c.x, c.y, radius, radius, 0.0f, a0, a1, true);
    g.setColour (look::outline.withMultipliedAlpha (alpha));
    g.strokePath (track, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));

    Path value; value.addCentredArc (c.x, c.y, radius, radius, 0.0f, a0, angle, true);
    g.setGradientFill (ColourGradient (look::accentB.withMultipliedAlpha (alpha), c.x - radius, c.y,
                                       look::accentA.withMultipliedAlpha (alpha), c.x + radius, c.y, false));
    g.strokePath (value, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));

    g.setColour (look::panel.brighter (0.08f));
    g.fillEllipse (Rectangle<float> (radius * 1.45f, radius * 1.45f).withCentre (c));
    const Point<float> tip (c.x + std::sin (angle) * radius * 0.52f, c.y - std::cos (angle) * radius * 0.52f);
    g.setColour (look::text.withMultipliedAlpha (alpha));
    g.fillEllipse (Rectangle<float> (4.5f, 4.5f).withCentre (tip));
}

void RessacLook::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    auto fill = b.getToggleState() ? look::accentA : look::panel;
    if (down) fill = fill.brighter (0.15f); else if (highlighted) fill = fill.brighter (0.07f);
    g.setColour (fill.withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.4f));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (b.getToggleState() ? look::accentA : look::outline);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
}

//==============================================================================
void WaveView::refresh()
{
    proc.getDisplay (data, impact, rate);
    rebuildPeaks();
    repaint();
}

void WaveView::rebuildPeaks()
{
    const int w = getWidth() - 2, n = data.getNumSamples();
    peaks.clear();
    if (w <= 0 || n <= 0 || data.getNumChannels() < 2) return;
    peaks.resize ((size_t) w);
    for (int px = 0; px < w; ++px)
    {
        const int a = (int) ((int64) px * n / w), b = jmax (a + 1, (int) ((int64) (px + 1) * n / w));
        peaks[(size_t) px] = jmax (data.getMagnitude (0, a, jmin (b, n) - a), data.getMagnitude (1, a, jmin (b, n) - a));
    }
}

void WaveView::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (look::panel);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (look::outline);
    g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);

    if (peaks.empty())
    {
        g.setColour (look::dim);
        g.setFont (15.0f);
        g.drawFittedText (fr ("Cliquez sur « Capturer » puis lancez la lecture,\nou déposez ici un fichier audio (WAV, AIFF, FLAC, MP3, OGG)."),
                          getLocalBounds().reduced (20), Justification::centred, 3);
        return;
    }

    const int w = (int) peaks.size(), n = data.getNumSamples();
    const float mid = r.getCentreY(), half = r.getHeight() * 0.5f - 22.0f;
    const float impactX = 1.0f + (float) w * (float) impact / (float) n;

    g.setGradientFill (ColourGradient (look::accentB, 0.0f, 0.0f, look::accentA, impactX, 0.0f, false));
    for (int px = 0; px < w; ++px)
    {
        const float x = 1.0f + (float) px;
        if (x >= impactX) g.setColour (look::dim.withAlpha (0.55f));
        const float hgt = jmax (0.6f, std::sqrt (jmin (1.0f, peaks[(size_t) px])) * half);
        g.fillRect (x, mid - hgt, 1.0f, hgt * 2.0f);
    }

    g.setColour (look::text.withAlpha (0.8f));
    g.drawVerticalLine ((int) impactX, 6.0f, r.getBottom() - 6.0f);
    g.setFont (11.5f);
    g.drawText ("impact", (int) impactX + 6, 6, 80, 14, Justification::left);
    g.setColour (look::accentA);
    g.drawText (fr ("montée ") + String ((double) impact / rate, 2) + " s", 10, 6, 200, 14, Justification::left);

    g.setColour (look::dim);
    g.drawText (fr ("Glissez la forme d'onde sur une piste audio — la fin du clip se cale sur le début du son"),
                getLocalBounds().reduced (10, 5), Justification::bottomLeft);

    const int pp = proc.getPreviewPosition();
    if (pp >= 0)
    {
        g.setColour (Colours::white);
        g.drawVerticalLine ((int) (1.0f + (float) w * (float) pp / (float) n), 2.0f, r.getBottom() - 2.0f);
    }
}

void WaveView::mouseDrag (const MouseEvent& e)
{
    if (draggingOut || e.getDistanceFromDragStart() < 8 || ! proc.hasRender()) return;

    const auto file = proc.writeRenderToFile();
    if (! file.existsAsFile()) return;

    draggingOut = true;
    Component::SafePointer<WaveView> safe (this);
    DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this,
                                                         [safe] { if (safe != nullptr) safe->draggingOut = false; });
}

//==============================================================================
namespace
{
enum KnobKind { percent, seconds, hertz, decibels, percent200 };
const char* const kFxIds[] = { "fxSweep", "fxShimmer", "fxPulse", "fxPitch", "fxDrive", "normalize" };
}

void RessacEditor::addKnob (const char* id, const String& name, int kind)
{
    auto* k = knobs.add (new Knob());
    k->slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (Slider::TextBoxBelow, false, 70, 16);
    k->slider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    k->slider.setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    k->slider.setColour (Slider::textBoxTextColourId, look::text);
    k->attachment = std::make_unique<APVTS::SliderAttachment> (proc.apvts, id, k->slider);

    k->slider.textFromValueFunction = [kind] (double v) -> String
    {
        switch (kind)
        {
            case seconds:    return String (v, 2) + " s";
            case hertz:      return v >= 1000.0 ? String (v / 1000.0, 1) + " kHz" : String (roundToInt (v)) + " Hz";
            case decibels:   return (v > 0.0 ? "+" : "") + String (v, 1) + " dB";
            default:         return String (roundToInt (v * 100.0)) + " %";
        }
    };
    k->slider.valueFromTextFunction = [kind] (const String& t) -> double
    {
        const double v = t.replaceCharacter (',', '.').retainCharacters ("0123456789.-").getDoubleValue();
        if (kind == hertz && t.containsIgnoreCase ("k")) return v * 1000.0;
        return (kind == percent || kind == percent200) ? v / 100.0 : v;
    };
    k->slider.updateText();

    k->label.setText (name, dontSendNotification);
    k->label.setFont (Font (12.5f));
    k->label.setColour (Label::textColourId, look::dim);
    k->label.setJustificationType (Justification::centred);
    addAndMakeVisible (k->slider);
    addAndMakeVisible (k->label);
}

RessacEditor::RessacEditor (RessacProcessor& p) : AudioProcessorEditor (&p), proc (p), wave (p)
{
    setLookAndFeel (&lookAndFeel);

    addAndMakeVisible (wave);
    wave.setMouseCursor (MouseCursor::DraggingHandCursor);

    captureButton.onClick = [this]
    {
        if (proc.getCaptureState() == RessacProcessor::idle) proc.armCapture(); else proc.stopCapture();
    };
    loadButton.setButtonText ("Charger...");
    loadButton.onClick = [this]
    {
        chooser = std::make_unique<FileChooser> (fr ("Choisir un fichier audio"), File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                              [this] (const FileChooser& fc)
                              {
                                  const auto f = fc.getResult();
                                  if (f.existsAsFile()) { const auto err = proc.loadFile (f); if (err.isNotEmpty()) setMessage (err, true); }
                              });
    };
    previewButton.onClick = [this] { proc.togglePreview(); };
    voiceButton.setButtonText ("Voix");
    instrumentButton.setButtonText ("Instrument");
    for (auto* b : { &voiceButton, &instrumentButton })
    {
        b->setRadioGroupId (1);
        b->setClickingTogglesState (true);
        addAndMakeVisible (b);
    }
    voiceButton.onClick = [this] { if (voiceButton.getToggleState()) setMode (0); };
    instrumentButton.onClick = [this] { if (instrumentButton.getToggleState()) setMode (1); };
    abButton.setClickingTogglesState (true);
    abButton.onClick = [this] { proc.setPreviewDry (abButton.getToggleState()); };
    folderButton.setButtonText ("Dossier des rendus");
    folderButton.onClick = [] { auto f = RessacProcessor::getRenderFolder(); f.createDirectory(); f.revealToUser(); };
    savePresetButton.setButtonText ("Enregistrer");
    savePresetButton.onClick = [this] { savePreset(); };
    for (auto* b : { &captureButton, &loadButton, &previewButton, &abButton, &folderButton, &savePresetButton }) addAndMakeVisible (b);

    presetBox.setTextWhenNothingSelected (fr ("Préréglages"));
    presetBox.onChange = [this] { if (presetBox.getSelectedId() > 0) proc.loadPreset (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);
    refreshPresets();

    lengthBox.addItemList ({ "1 temps", "2 temps", "1 mesure", "2 mesures", "4 mesures", "Libre" }, 1);
    lengthAttachment = std::make_unique<APVTS::ComboBoxAttachment> (proc.apvts, "length", lengthBox);
    pulseBox.addItemList ({ "1/4", "1/8", "1/8T", "1/16", "1/32" }, 1);
    pulseAttachment = std::make_unique<APVTS::ComboBoxAttachment> (proc.apvts, "pulseRate", pulseBox);
    addAndMakeVisible (lengthBox);
    addAndMakeVisible (pulseBox);

    for (auto* l : { &lengthLabel, &fxLabel, &statusLabel })
    {
        l->setFont (Font (12.5f));
        l->setColour (Label::textColourId, look::dim);
        addAndMakeVisible (l);
    }
    lengthLabel.setText (fr ("Durée"), dontSendNotification);
    fxLabel.setText ("Effets", dontSendNotification);
    statusLabel.setJustificationType (Justification::centredRight);

    addKnob ("free",    "Libre",            seconds);
    addKnob ("source",  "Source",           seconds);
    addKnob ("size",    "Taille",           percent);
    addKnob ("damp",    "Amorti",           percent);
    addKnob ("deess",   fr ("Dé-esseur"),   percent);
    addKnob ("curve",   "Courbe",           percent);
    addKnob ("tail",    fr ("Débord"),      seconds);
    addKnob ("lowcut",  "Coupe-bas",        hertz);
    addKnob ("highcut", "Coupe-haut",       hertz);
    addKnob ("width",   "Largeur",          percent200);
    addKnob ("pulseDepth", "Profondeur",    percent);
    addKnob ("gain",    "Gain",             decibels);

    const String fxNames[] = { "Balayage", "Shimmer", "Pulsation", fr ("Montée de ton"), "Saturation", "Normaliser" };
    for (int i = 0; i < 6; ++i)
    {
        auto* b = fxButtons.add (new TextButton (fxNames[i]));
        b->setClickingTogglesState (true);
        buttonAttachments.add (new APVTS::ButtonAttachment (proc.apvts, kFxIds[i], *b));
        addAndMakeVisible (b);
    }

    setSize (940, 500);
    startTimerHz (30);
    timerCallback();
}

RessacEditor::~RessacEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void RessacEditor::refreshPresets()
{
    presetBox.clear (dontSendNotification);
    presetBox.addItemList (proc.getPresetNames(), 1);
}

void RessacEditor::savePreset()
{
    auto* w = new AlertWindow (fr ("Enregistrer le préréglage"), "Nom :", MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel (&lookAndFeel);
    w->addTextEditor ("name", "", {});
    w->addButton ("OK", 1, KeyPress (KeyPress::returnKey));
    w->addButton ("Annuler", 0, KeyPress (KeyPress::escapeKey));
    Component::SafePointer<RessacEditor> safe (this);
    w->enterModalState (true, ModalCallbackFunction::create ([safe, w] (int result)
    {
        const auto name = w->getTextEditorContents ("name");
        w->setLookAndFeel (nullptr);
        if (safe == nullptr || result != 1) return;
        if (safe->proc.saveUserPreset (name)) { safe->refreshPresets(); safe->setMessage (fr ("Préréglage enregistré."), false); }
        else safe->setMessage (fr ("Impossible d'enregistrer ce préréglage."), true);
    }), true);
}

void RessacEditor::setMode (int index)
{
    if (auto* p = proc.apvts.getParameter ("mode"))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 ((float) index));
        p->endChangeGesture();
    }
}

void RessacEditor::setMessage (const String& m, bool isError)
{
    message = m; messageIsError = isError; messageTicks = 150;
}

void RessacEditor::filesDropped (const StringArray& files, int, int)
{
    if (files.isEmpty()) return;
    const auto err = proc.loadFile (File (files[0]));
    if (err.isNotEmpty()) setMessage (err, true);
}

void RessacEditor::timerCallback()
{
    proc.finishCaptureIfDone();

    const auto state = proc.getCaptureState();
    captureButton.setToggleState (state != RessacProcessor::idle, dontSendNotification);
    captureButton.setButtonText (state == RessacProcessor::armed ? fr ("En attente du son... (annuler)")
                               : state == RessacProcessor::recording ? fr ("Capture ") + String (proc.getCaptureSeconds(), 1) + fr (" s (arrêter)")
                               : String ("Capturer"));

    const bool has = proc.hasRender();
    previewButton.setEnabled (has);
    previewButton.setToggleState (proc.isPreviewing(), dontSendNotification);
    previewButton.setButtonText (proc.isPreviewing() ? fr ("Arrêter") : fr ("Écouter"));

    if (proc.getRenderCount() != lastRenderCount)
    {
        lastRenderCount = proc.getRenderCount();
        wave.refresh();
    }
    else if (proc.isPreviewing() || wave.isMouseOverOrDragging())
        wave.repaint();

    const bool instrument = (int) proc.apvts.getRawParameterValue ("mode")->load() == 1;
    voiceButton.setToggleState (! instrument, dontSendNotification);
    instrumentButton.setToggleState (instrument, dontSendNotification);
    knobs[4]->slider.setEnabled (! instrument);          // le dé-esseur ne sert qu'aux voix

    const bool pulseOn = fxButtons[2]->getToggleState();
    if (pulseOn && lengthBox.getSelectedId() != 2)     // pulsation : durée verrouillée à 1/2 mesure
        lengthBox.setSelectedId (2, sendNotificationSync);
    lengthBox.setEnabled (! pulseOn);
    knobs[0]->slider.setEnabled (! pulseOn && lengthBox.getSelectedId() == 6);
    pulseBox.setEnabled (pulseOn);
    knobs[10]->slider.setEnabled (pulseOn);
    abButton.setButtonText (abButton.getToggleState() ? fr ("Avant : original") : fr ("Après : effet"));

    if (messageTicks > 0 && --messageTicks == 0) message.clear();
    if (message.isNotEmpty())
    {
        statusLabel.setColour (Label::textColourId, messageIsError ? look::warn : look::accentA);
        statusLabel.setText (message, dontSendNotification);
    }
    else
    {
        statusLabel.setColour (Label::textColourId, look::dim);
        const auto name = proc.getSourceName();
        String s = name.isEmpty() ? String ("Aucune source") : "Source : " + name + " (" + String (proc.getSourceSeconds(), 1) + " s)";
        s << "   |   " << String (proc.getBpm(), 1) << " BPM";
        if (proc.isRendering()) s << "   |   calcul...";
        statusLabel.setText (s, dontSendNotification);
    }
}

//==============================================================================
void RessacEditor::paint (Graphics& g)
{
    g.fillAll (look::bg);

    // Lueur du bandeau
    g.setGradientFill (ColourGradient (look::accentB.withAlpha (0.13f), 40.0f, 10.0f, look::bg.withAlpha (0.0f), 420.0f, 10.0f, true));
    g.fillRect (0, 0, getWidth(), 130);

    // Logo : trois vagues qui refluent
    for (int k = 0; k < 3; ++k)
    {
        Path w;
        const float x0 = 20.0f, wid = 30.0f, y = 19.0f + (float) k * 8.0f, amp = 3.2f - (float) k * 0.6f;
        for (int i = 0; i <= 30; ++i)
        {
            const float t = (float) i / 30.0f;
            const float px = x0 + t * wid, py = y - amp * std::sin (t * MathConstants<float>::twoPi + (float) k * 0.9f);
            if (i == 0) w.startNewSubPath (px, py); else w.lineTo (px, py);
        }
        g.setGradientFill (ColourGradient (look::accentA.withAlpha (1.0f - 0.28f * (float) k), x0, 0.0f,
                                           look::accentB.withAlpha (1.0f - 0.28f * (float) k), x0 + wid, 0.0f, false));
        g.strokePath (w, PathStrokeType (2.6f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    // Titre en dégradé, lettres espacées
    const Font tf = Font (27.0f, Font::bold).withExtraKerningFactor (0.16f);
    GlyphArrangement ga;
    ga.addLineOfText (tf, "RESSAC", 62.0f, 37.0f);
    Path tp; ga.createPath (tp);
    const auto tb = tp.getBounds();
    g.setColour (look::accentA.withAlpha (0.18f));                    // halo
    g.fillPath (tp, AffineTransform::translation (0.0f, 1.5f));
    g.setGradientFill (ColourGradient (look::text, tb.getX(), tb.getY(), look::accentA, tb.getRight(), tb.getBottom(), false));
    g.fillPath (tp);

    // Sous-titre
    const float sx = tb.getRight() + 14.0f;
    g.setColour (look::outline.brighter (0.3f));
    g.fillRect (sx, 17.0f, 1.0f, 22.0f);
    g.setFont (Font (10.5f, Font::bold).withExtraKerningFactor (0.14f));
    g.setColour (look::accentA.withAlpha (0.85f));
    g.drawText ("REVERSE REVERB", (int) sx + 12, 15, 160, 13, Justification::left);
    g.setColour (look::dim);
    g.drawText ("RISER  /  VST3", (int) sx + 12, 29, 160, 13, Justification::left);

    // Filet dégradé
    g.setGradientFill (ColourGradient (look::accentA.withAlpha (0.7f), 20.0f, 0.0f, look::outline, (float) getWidth() * 0.5f, 0.0f, false));
    g.fillRect (20.0f, 54.0f, (float) getWidth() - 40.0f, 1.0f);
}

void RessacEditor::resized()
{
    auto r = getLocalBounds().reduced (20, 0);

    auto header = r.removeFromTop (54).withTrimmedTop (13).withTrimmedBottom (11);
    savePresetButton.setBounds (header.removeFromRight (100));
    header.removeFromRight (8);
    presetBox.setBounds (header.removeFromRight (210));
    auto modeArea = header.withTrimmedLeft (370);
    voiceButton.setBounds (modeArea.removeFromLeft (90));
    modeArea.removeFromLeft (4);
    instrumentButton.setBounds (modeArea.removeFromLeft (110));

    r.removeFromTop (12);
    auto row = r.removeFromTop (32);
    captureButton.setBounds (row.removeFromLeft (220));
    row.removeFromLeft (8);
    loadButton.setBounds (row.removeFromLeft (100));
    row.removeFromLeft (8);
    previewButton.setBounds (row.removeFromLeft (100));
    row.removeFromLeft (8);
    abButton.setBounds (row.removeFromLeft (140));
    row.removeFromLeft (12);
    statusLabel.setBounds (row);

    r.removeFromTop (10);
    wave.setBounds (r.removeFromTop (170));

    r.removeFromTop (14);
    row = r.removeFromTop (30);
    lengthLabel.setBounds (row.removeFromLeft (44));
    lengthBox.setBounds (row.removeFromLeft (120));
    row.removeFromLeft (22);
    fxLabel.setBounds (row.removeFromLeft (44));
    for (int i = 0; i < 5; ++i)
    {
        fxButtons[i]->setBounds (row.removeFromLeft (i == 3 ? 112 : 88));
        row.removeFromLeft (6);
        if (i == 2) { pulseBox.setBounds (row.removeFromLeft (70)); row.removeFromLeft (6); }
    }
    fxButtons[5]->setBounds (row.removeFromRight (92));

    r.removeFromTop (16);
    auto knobRow = r.removeFromTop (106);
    const int kw = knobRow.getWidth() / knobs.size();
    for (auto* k : knobs)
    {
        auto cell = knobRow.removeFromLeft (kw);
        k->label.setBounds (cell.removeFromTop (16));
        k->slider.setBounds (cell.reduced (2, 0));
    }

    folderButton.setBounds (getWidth() - 20 - 150, getHeight() - 36, 150, 24);
}
