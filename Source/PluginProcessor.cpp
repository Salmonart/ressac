#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

namespace
{
const float kLengthBeats[] = { 1.0f, 2.0f, 4.0f, 8.0f, 16.0f };   // dernier choix = libre
const float kPulsePerBeat[] = { 1.0f, 2.0f, 3.0f, 4.0f, 8.0f };   // 1/4, 1/8, 1/8T, 1/16, 1/32
const double kCaptureSeconds = 6.0;

struct Factory { const char* name; std::vector<std::pair<const char*, float>> values; };

// Valeurs réelles (non normalisées). Tout paramètre absent reprend sa valeur par défaut.
const Factory kFactory[] = {
    { "Classique", {} },
    { "Voix douce", { { "deess", 0.9f }, { "damp", 0.6f }, { "highcut", 9000.0f }, { "curve", 0.4f } } },
    { "Montee epique",
      { { "length", 3.0f }, { "size", 0.9f }, { "fxSweep", 1.0f }, { "fxPitch", 1.0f }, { "width", 1.6f } } },
    { "Shimmer", { { "fxShimmer", 1.0f }, { "size", 0.85f }, { "damp", 0.15f }, { "lowcut", 300.0f }, { "width", 1.8f } } },
    { "Pulsation club", { { "length", 1.0f }, { "fxPulse", 1.0f }, { "pulseRate", 3.0f }, { "pulseDepth", 0.9f }, { "fxSweep", 1.0f }, { "fxDrive", 1.0f } } },
    { "Aspiration courte", { { "length", 1.0f }, { "size", 0.3f }, { "curve", 0.7f }, { "source", 0.3f } } },
    { "Sombre", { { "damp", 0.9f }, { "highcut", 4000.0f }, { "fxDrive", 1.0f }, { "lowcut", 60.0f } } },
    { "Voix", { { "mode", 0.0f }, { "deess", 0.85f }, { "damp", 0.5f }, { "highcut", 12000.0f }, { "lowcut", 150.0f }, { "source", 0.8f } } },
    { "Instrument", { { "mode", 1.0f }, { "size", 0.7f }, { "damp", 0.3f }, { "highcut", 18000.0f }, { "lowcut", 80.0f }, { "source", 1.5f }, { "curve", 0.3f } } },
};
const int kNumFactory = (int) (sizeof (kFactory) / sizeof (kFactory[0]));
}

//==============================================================================
AudioProcessorValueTreeState::ParameterLayout RessacProcessor::createLayout()
{
    using P = AudioParameterFloat; using B = AudioParameterBool; using C = AudioParameterChoice;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto skewed = [] (float lo, float hi, float centre) { NormalisableRange<float> r (lo, hi); r.setSkewForCentre (centre); return r; };

    l.add (std::make_unique<C> (ParameterID { "length", 1 }, "Duree",
                                StringArray { "1 temps", "2 temps", "1 mesure", "2 mesures", "4 mesures", "Libre" }, 2));
    l.add (std::make_unique<P> (ParameterID { "free", 1 }, "Duree libre", skewed (0.25f, 16.0f, 3.0f), 2.0f));
    l.add (std::make_unique<P> (ParameterID { "source", 1 }, "Source", skewed (0.1f, 4.0f, 1.0f), 0.8f));
    l.add (std::make_unique<P> (ParameterID { "size", 1 }, "Taille", NormalisableRange<float> (0.0f, 1.0f), 0.6f));
    l.add (std::make_unique<P> (ParameterID { "damp", 1 }, "Amorti", NormalisableRange<float> (0.0f, 1.0f), 0.4f));
    l.add (std::make_unique<P> (ParameterID { "deess", 1 }, "De-esseur", NormalisableRange<float> (0.0f, 1.0f), 0.7f));
    l.add (std::make_unique<P> (ParameterID { "curve", 1 }, "Courbe", NormalisableRange<float> (0.0f, 1.0f), 0.2f));
    l.add (std::make_unique<P> (ParameterID { "tail", 1 }, "Debord", NormalisableRange<float> (0.0f, 1.0f), 0.0f));
    l.add (std::make_unique<P> (ParameterID { "lowcut", 1 }, "Coupe-bas", skewed (20.0f, 1000.0f, 200.0f), 120.0f));
    l.add (std::make_unique<P> (ParameterID { "highcut", 1 }, "Coupe-haut", skewed (2000.0f, 20000.0f, 8000.0f), 16000.0f));
    l.add (std::make_unique<P> (ParameterID { "width", 1 }, "Largeur", NormalisableRange<float> (0.0f, 2.0f), 1.0f));
    l.add (std::make_unique<P> (ParameterID { "gain", 1 }, "Gain", NormalisableRange<float> (-24.0f, 12.0f), 0.0f));
    l.add (std::make_unique<B> (ParameterID { "normalize", 1 }, "Normaliser", true));
    l.add (std::make_unique<B> (ParameterID { "fxSweep", 1 }, "Balayage", false));
    l.add (std::make_unique<B> (ParameterID { "fxShimmer", 1 }, "Shimmer", false));
    l.add (std::make_unique<B> (ParameterID { "fxPulse", 1 }, "Pulsation", false));
    l.add (std::make_unique<B> (ParameterID { "fxPitch", 1 }, "Montee de ton", false));
    l.add (std::make_unique<B> (ParameterID { "fxDrive", 1 }, "Saturation", false));
    l.add (std::make_unique<C> (ParameterID { "pulseRate", 1 }, "Vitesse pulsation", StringArray { "1/4", "1/8", "1/8T", "1/16", "1/32" }, 1));
    l.add (std::make_unique<P> (ParameterID { "pulseDepth", 1 }, "Profondeur pulsation", NormalisableRange<float> (0.0f, 1.0f), 0.85f));
    l.add (std::make_unique<C> (ParameterID { "mode", 1 }, "Mode", StringArray { "Voix", "Instrument" }, 0));
    return l;
}

RessacProcessor::RessacProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      Thread ("Ressac render"),
      apvts (*this, nullptr, "RESSAC", createLayout())
{
    for (auto* p : getParameters())
        if (auto* wp = dynamic_cast<AudioProcessorParameterWithID*> (p))
            apvts.addParameterListener (wp->paramID, this);

    captureBuffer.setSize (2, (int) (kCaptureSeconds * 48000.0));
    startThread();
}

RessacProcessor::~RessacProcessor()
{
    stopThread (4000);
}

bool RessacProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == AudioChannelSet::mono() || out == AudioChannelSet::stereo()) && out == layouts.getMainInputChannelSet();
}

void RessacProcessor::prepareToPlay (double sampleRate, int)
{
    capState = idle;
    capLen = 0;
    currentRate = sampleRate;
    captureBuffer.setSize (2, (int) (kCaptureSeconds * sampleRate), false, true, false);
}

//==============================================================================
void RessacProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chs = buffer.getNumChannels();
    if (n == 0 || chs == 0) return;

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm())
                if (*bpm > 20.0 && *bpm < 400.0)
                    hostBpm = *bpm;

    // --- Capture de l'entrée -------------------------------------------------
    int st = capState.load();
    if (st == armed || st == recording)
    {
        const float* l = buffer.getReadPointer (0);
        const float* r = chs > 1 ? buffer.getReadPointer (1) : l;
        int start = 0;

        if (st == armed)
        {
            start = -1;
            for (int i = 0; i < n; ++i)
                if (std::abs (l[i]) > 0.003f || std::abs (r[i]) > 0.003f) { start = i; break; }

            if (start >= 0)
            {
                capLen = 0;
                int expected = armed;
                st = capState.compare_exchange_strong (expected, recording) ? (int) recording : expected;
            }
        }

        if (st == recording && start >= 0)
        {
            const int len = capLen.load();
            const int todo = jmin (captureBuffer.getNumSamples() - len, n - start);
            if (todo > 0)
            {
                captureBuffer.copyFrom (0, len, l + start, todo);
                captureBuffer.copyFrom (1, len, r + start, todo);
                capLen = len + todo;
            }
            if (len + todo >= captureBuffer.getNumSamples())
            {
                int expected = recording;
                capState.compare_exchange_strong (expected, done);
            }
        }
    }

    // --- Écoute du rendu (ajoutée au signal direct) --------------------------
    int pp = previewPos.load();
    if (pp >= 0)
    {
        SpinLock::ScopedTryLockType lock (previewLock);
        const auto& pb = previewDry.load() ? previewSource : preview;
        if (lock.isLocked() && pb.getNumChannels() == 2)
        {
            const int todo = jmin (n, pb.getNumSamples() - pp);
            if (todo > 0)
                for (int ch = 0; ch < chs; ++ch)
                    buffer.addFrom (ch, 0, pb, jmin (ch, 1), pp, todo, chs == 1 ? 0.5f : 1.0f);
            if (chs == 1 && todo > 0)
                buffer.addFrom (0, 0, pb, 1, pp, todo, 0.5f);

            const int next = pp + jmax (0, todo);
            previewPos.compare_exchange_strong (pp, next >= pb.getNumSamples() ? -1 : next);
        }
    }
}

//==============================================================================
void RessacProcessor::armCapture()
{
    previewPos = -1;
    capLen = 0;
    capState = armed;
}

void RessacProcessor::stopCapture()
{
    int expected = recording;
    if (! capState.compare_exchange_strong (expected, done))
        capState = idle;
}

double RessacProcessor::getCaptureSeconds() const
{
    return capLen.load() / jmax (1.0, currentRate.load());
}

void RessacProcessor::finishCaptureIfDone()
{
    if (capState.load() != done) return;

    const int len = jmin (capLen.load(), captureBuffer.getNumSamples());
    ressac::Stereo s;
    if (len > 0)
    {
        s.l.assign (captureBuffer.getReadPointer (0), captureBuffer.getReadPointer (0) + len);
        s.r.assign (captureBuffer.getReadPointer (1), captureBuffer.getReadPointer (1) + len);
    }
    capState = idle;
    if (len > 256)
        setSource (std::move (s), currentRate.load(), "Capture");
}

void RessacProcessor::setSource (ressac::Stereo s, double rate, const String& name)
{
    {
        const ScopedLock sl (sourceLock);
        source = std::move (s);
        sourceRate = rate;
        sourceName = name;
    }
    renderFlag = true;
}

String RessacProcessor::getSourceName() const   { const ScopedLock sl (sourceLock); return sourceName; }
double RessacProcessor::getSourceSeconds() const { const ScopedLock sl (sourceLock); return (double) source.size() / jmax (1.0, sourceRate); }

String RessacProcessor::loadFile (const File& file)
{
    AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr || reader->sampleRate <= 0.0 || reader->lengthInSamples <= 0)
        return fr ("Format audio non reconnu : ") + file.getFileName();

    const int toRead = (int) jmin<int64> (reader->lengthInSamples, (int64) (reader->sampleRate * 30.0));
    AudioBuffer<float> buf (2, toRead);
    reader->read (&buf, 0, toRead, 0, true, true);
    if (reader->numChannels == 1) buf.copyFrom (1, 0, buf, 0, 0, toRead);

    // Le point d'impact est le premier son : on retire le silence initial.
    int first = 0;
    for (; first < toRead; ++first)
        if (std::abs (buf.getSample (0, first)) > 0.003f || std::abs (buf.getSample (1, first)) > 0.003f) break;
    if (first >= toRead - 256)
        return fr ("Ce fichier est silencieux.");

    const int keep = jmin (toRead - first, (int) (reader->sampleRate * kCaptureSeconds));
    ressac::Stereo s;
    s.l.assign (buf.getReadPointer (0) + first, buf.getReadPointer (0) + first + keep);
    s.r.assign (buf.getReadPointer (1) + first, buf.getReadPointer (1) + first + keep);
    setSource (std::move (s), reader->sampleRate, file.getFileNameWithoutExtension());
    return {};
}

//==============================================================================
double RessacProcessor::getRiserSeconds (double bpm) const
{
    int choice = (int) raw ("length");
    if (raw ("fxPulse") > 0.5f) choice = 1;          // pulsation : durée verrouillée à 1/2 mesure (2 temps)
    if (choice >= 5) return raw ("free");
    return jlimit (0.1, 60.0, (double) kLengthBeats[jlimit (0, 4, choice)] * 60.0 / jmax (20.0, bpm));
}

ressac::Params RessacProcessor::snapshotParams (double rate, double bpm) const
{
    ressac::Params p;
    p.sampleRate    = rate;
    p.riserSeconds  = (float) getRiserSeconds (bpm);
    p.sourceSeconds = raw ("source");
    p.size          = raw ("size");
    p.damping       = raw ("damp");
    p.deEss         = (int) raw ("mode") == 1 ? 0.0f : raw ("deess");   // Instrument : pas de dé-esseur
    p.curve         = raw ("curve");
    p.tailSeconds   = raw ("tail");
    p.lowCutHz      = raw ("lowcut");
    p.highCutHz     = raw ("highcut");
    p.width         = raw ("width");
    p.gainDb        = raw ("gain");
    p.normalize     = raw ("normalize") > 0.5f;
    p.fxSweep       = raw ("fxSweep") > 0.5f;
    p.fxShimmer     = raw ("fxShimmer") > 0.5f;
    p.fxPulse       = raw ("fxPulse") > 0.5f;
    p.fxPitch       = raw ("fxPitch") > 0.5f;
    p.fxDrive       = raw ("fxDrive") > 0.5f;
    p.pulseHz       = (float) (bpm / 60.0) * kPulsePerBeat[jlimit (0, 4, (int) raw ("pulseRate"))];
    p.pulseDepth    = raw ("pulseDepth");
    return p;
}

void RessacProcessor::run()
{
    double lastBpm = 0.0;

    while (! threadShouldExit())
    {
        wait (40);
        const double bpm = hostBpm.load();
        bool need = renderFlag.exchange (false);
        const bool tempoDependent = (int) raw ("length") < 5 || raw ("fxPulse") > 0.5f;
        if (tempoDependent && std::abs (bpm - lastBpm) > 0.005) need = true;
        if (! need) continue;
        lastBpm = bpm;

        ressac::Stereo src; double rate;
        {
            const ScopedLock sl (sourceLock);
            src = source; rate = sourceRate;
        }
        if (src.size() < 64) continue;

        const auto p = snapshotParams (rate, bpm);
        rendering = true;
        auto out = ressac::render (src, p, [this] { return threadShouldExit() || renderFlag.load(); });
        rendering = false;
        if (out.size() == 0) continue;

        const int n = (int) out.size();
        const int nR = jmin (n, (int) (p.riserSeconds * rate));
        AudioBuffer<float> riser (2, n);
        riser.copyFrom (0, 0, out.l.data(), n);
        riser.copyFrom (1, 0, out.r.data(), n);

        // Écoute : la montée suivie de la source, pour juger la transition.
        const int srcKeep = jmin ((int) src.size(), (int) (3.0 * rate));
        AudioBuffer<float> pv (2, jmax (n, nR + srcKeep));
        pv.clear();
        pv.copyFrom (0, 0, riser, 0, 0, n);
        pv.copyFrom (1, 0, riser, 1, 0, n);
        pv.addFrom (0, nR, src.l.data(), srcKeep);
        pv.addFrom (1, nR, src.r.data(), srcKeep);
        const int fade = jmin (srcKeep, (int) (0.05 * rate));
        if (fade > 0) pv.applyGainRamp (pv.getNumSamples() - fade, fade, 1.0f, 0.0f);

        AudioBuffer<float> dry (2, srcKeep);       // « Avant » : la source seule, sans effet
        dry.copyFrom (0, 0, src.l.data(), srcKeep);
        dry.copyFrom (1, 0, src.r.data(), srcKeep);
        if (fade > 0) dry.applyGainRamp (srcKeep - fade, fade, 1.0f, 0.0f);

        AudioBuffer<float> pvCopy (pv);
        {
            const ScopedLock sl (resultLock);
            riserBuf = std::move (riser);
            displayBuf = std::move (pvCopy);
            impact = nR;
            resultRate = rate;
        }
        {
            const SpinLock::ScopedLockType sl (previewLock);
            std::swap (preview, pv);
            std::swap (previewSource, dry);
            previewRate = rate;
            previewPos = -1;
        }
        ++renderCount;
    }
}

bool RessacProcessor::hasRender() const
{
    const ScopedLock sl (resultLock);
    return riserBuf.getNumSamples() > 0;
}

void RessacProcessor::getDisplay (AudioBuffer<float>& dest, int& impactSample, double& rate) const
{
    const ScopedLock sl (resultLock);
    dest.makeCopyOf (displayBuf);
    impactSample = impact;
    rate = resultRate;
}

void RessacProcessor::togglePreview()
{
    if (previewPos.load() >= 0) { previewPos = -1; return; }
    const SpinLock::ScopedLockType sl (previewLock);
    const auto& pb = previewDry.load() ? previewSource : preview;
    if (pb.getNumSamples() > 0 && std::abs (previewRate - currentRate.load()) < 1.0)
        previewPos = 0;
}

void RessacProcessor::setPreviewDry (bool dry)
{
    if (previewDry.exchange (dry) == dry) return;
    if (previewPos.load() >= 0) previewPos = 0;       // en cours d'écoute : on repart du début avec l'autre version
}

File RessacProcessor::getRenderFolder()
{
    return File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("Ressac").getChildFile ("Rendus");
}

File RessacProcessor::getPresetFolder()
{
    return File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Ressac").getChildFile ("Presets");
}

File RessacProcessor::writeRenderToFile()
{
    AudioBuffer<float> buf; double rate;
    {
        const ScopedLock sl (resultLock);
        buf.makeCopyOf (riserBuf);
        rate = resultRate;
    }
    if (buf.getNumSamples() == 0) return {};

    auto folder = getRenderFolder();
    if (! folder.createDirectory()) folder = File::getSpecialLocation (File::tempDirectory);

    const auto name = File::createLegalFileName (getSourceName()).substring (0, 40);
    const auto file = folder.getChildFile ("Ressac_" + (name.isEmpty() ? String ("riser") : name) + "_"
                                           + Time::getCurrentTime().formatted ("%Y%m%d_%H%M%S") + ".wav");
    file.deleteFile();

    WavAudioFormat wav;
    if (auto stream = file.createOutputStream())
    {
        if (std::unique_ptr<AudioFormatWriter> writer { wav.createWriterFor (stream.get(), rate, 2, 24, {}, 0) })
        {
            stream.release();
            writer->writeFromAudioSampleBuffer (buf, 0, buf.getNumSamples());
            writer.reset();
            return file;
        }
    }
    return {};
}

//==============================================================================
StringArray RessacProcessor::getPresetNames() const
{
    StringArray names;
    for (auto& f : kFactory) names.add (f.name);
    names.set (2, fr ("Mont\xc3\xa9""e \xc3\xa9pique"));
    auto files = getPresetFolder().findChildFiles (File::findFiles, false, "*.ressac");
    files.sort();
    for (auto& f : files)
        names.add (f.getFileNameWithoutExtension());
    return names;
}

void RessacProcessor::applyValues (const NamedValueSet& values)
{
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (p))
        {
            const float v = values.contains (rp->paramID) ? rp->convertTo0to1 ((float) values[rp->paramID]) : rp->getDefaultValue();
            rp->beginChangeGesture();
            rp->setValueNotifyingHost (v);
            rp->endChangeGesture();
        }
}

void RessacProcessor::loadPreset (int index)
{
    NamedValueSet values;
    if (index >= 0 && index < kNumFactory)
    {
        for (auto& kv : kFactory[index].values) values.set (kv.first, kv.second);
    }
    else
    {
        auto files = getPresetFolder().findChildFiles (File::findFiles, false, "*.ressac");
        files.sort();
        const int i = index - kNumFactory;
        if (i < 0 || i >= files.size()) return;
        if (auto xml = parseXML (files[i]))
            for (int a = 0; a < xml->getNumAttributes(); ++a)
                values.set (xml->getAttributeName (a), xml->getAttributeValue (a).getFloatValue());
    }
    applyValues (values);
}

bool RessacProcessor::saveUserPreset (const String& name)
{
    const auto legal = File::createLegalFileName (name.trim());
    if (legal.isEmpty() || ! getPresetFolder().createDirectory()) return false;

    XmlElement xml ("RessacPreset");
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (p))
            xml.setAttribute (rp->paramID, (double) rp->convertFrom0to1 (rp->getValue()));
    return xml.writeTo (getPresetFolder().getChildFile (legal + ".ressac"));
}

//==============================================================================
void RessacProcessor::getStateInformation (MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void RessacProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
    renderFlag = true;
}

AudioProcessorEditor* RessacProcessor::createEditor() { return new RessacEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RessacProcessor(); }
