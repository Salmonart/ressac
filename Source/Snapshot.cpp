// Banc d'essai Linux : instancie le plugin, lui donne une source, attend le rendu,
// exerce le fil audio (capture + écoute) et enregistre une image de l'interface.
#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    int fails = 0;
    auto check = [&] (bool ok, const char* what) { printf ("%s %s\n", ok ? "ok   " : "ECHEC", what); if (! ok) ++fails; };
    auto pump = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };

    RessacProcessor proc;
    proc.setPlayConfigDetails (2, 2, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);

    // Source jouée "par l'hôte" : 0,5 s de silence puis une note qui décroît.
    AudioBuffer<float> block (2, 512); MidiBuffer midi;
    auto feed = [&] (int64 from, int numBlocks, bool signal)
    {
        float maxOut = 0;
        for (int b = 0; b < numBlocks; ++b)
        {
            for (int i = 0; i < 512; ++i)
            {
                const double t = (double) (from + b * 512 + i) / 48000.0;
                float x = 0;
                if (signal && t > 0.5)
                    for (int h = 1; h < 6; ++h) x += (float) (0.3 / h * std::sin (MathConstants<double>::twoPi * 196.0 * h * t) * std::exp (-(t - 0.5) * 1.2));
                block.setSample (0, i, x); block.setSample (1, i, x);
            }
            proc.processBlock (block, midi);
            maxOut = jmax (maxOut, block.getMagnitude (0, 512));
        }
        return maxOut;
    };

    std::unique_ptr<AudioProcessorEditor> ed (proc.createEditor());
    check (ed != nullptr && ed->getWidth() == 940, "editeur cree");

    proc.armCapture();
    feed (0, 60, true);
    check (proc.getCaptureState() == RessacProcessor::recording, "capture declenchee par le son");
    check (std::abs (proc.getCaptureSeconds() - (60 * 512 / 48000.0 - 0.5)) < 0.02, "silence initial ignore");
    feed (60 * 512, 600, true);
    check (proc.getCaptureState() == RessacProcessor::done, "capture terminee apres 6 s");
    pump (400);
    check (proc.getCaptureState() == RessacProcessor::idle && proc.getSourceName() == "Capture", "source installee");
    for (int i = 0; i < 50 && ! proc.hasRender(); ++i) pump (100);
    check (proc.hasRender(), "rendu disponible");

    AudioBuffer<float> disp; int impact = 0; double rate = 0;
    proc.getDisplay (disp, impact, rate);
    check (impact == 96000, "1 mesure a 120 BPM = 2,00 s");

    const int count = proc.getRenderCount();
    proc.apvts.getParameter ("fxSweep")->setValueNotifyingHost (1.0f);
    for (int i = 0; i < 50 && proc.getRenderCount() == count; ++i) pump (100);
    check (proc.getRenderCount() > count, "nouveau rendu apres changement de parametre");

    proc.togglePreview();
    check (proc.isPreviewing(), "ecoute lancee");
    const float lvl = feed (0, 400, false);
    check (lvl > 0.3f, "l'ecoute sort du son sur une entree muette");
    feed (0, 300, false);
    check (! proc.isPreviewing(), "l'ecoute s'arrete en fin de rendu");

    const auto f = proc.writeRenderToFile();
    AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> rd (fm.createReaderFor (f));
    check (rd != nullptr && rd->lengthInSamples == 96000 && rd->bitsPerSample == 24 && rd->numChannels == 2, "WAV 24 bits ecrit et relisible");
    if (rd != nullptr) printf ("      %s\n", f.getFullPathName().toRawUTF8());

    check (proc.loadFile (f).isEmpty() && proc.getSourceName().startsWith ("Ressac_"), "chargement d'un fichier audio");
    check (proc.saveUserPreset ("Essai") && proc.getPresetNames().contains ("Essai"), "prereglage utilisateur enregistre");
    proc.loadPreset (4);
    check (proc.apvts.getRawParameterValue ("fxPulse")->load() > 0.5f && (int) proc.apvts.getRawParameterValue ("length")->load() == 1, "prereglage d'usine applique");
    check (std::abs (proc.getRiserSeconds (120.0) - 1.0) < 1.0e-6, "pulsation : duree verrouillee a 1/2 mesure (1,00 s a 120 BPM)");
    proc.apvts.getParameter ("length")->setValueNotifyingHost (proc.apvts.getParameter ("length")->convertTo0to1 (4.0f));
    check (std::abs (proc.getRiserSeconds (120.0) - 1.0) < 1.0e-6, "pulsation : le choix de duree est ignore");
    proc.apvts.getParameter ("fxPulse")->setValueNotifyingHost (0.0f);
    check (std::abs (proc.getRiserSeconds (120.0) - 8.0) < 1.0e-6, "sans pulsation : 4 mesures = 8,00 s a 120 BPM");
    for (int i = 0; i < 40; ++i) pump (100);
    check ((int) proc.apvts.getParameterRange ("pulseRate").end == 4, "pulsation : 5 vitesses (jusqu'au 1/32)");
    check (proc.apvts.getParameter ("pulseDepth") != nullptr && std::abs (proc.apvts.getRawParameterValue ("pulseDepth")->load() - 0.9f) < 1.0e-4, "profondeur de pulsation reglable (0,90 via le prereglage)");

    // Avant / Après : la source seule doit sortir fort des le debut, la montee demarre bas
    proc.loadPreset (0);
    {
        ressac::Stereo tone; tone.resize (48000);
        for (size_t i = 0; i < tone.size(); ++i)
            tone.l[i] = tone.r[i] = 0.4f * (float) std::sin (MathConstants<double>::twoPi * 220.0 * (double) i / 48000.0);
        const int before = proc.getRenderCount();
        proc.setSource (std::move (tone), 48000.0, "Tone");
        for (int i = 0; i < 60 && proc.getRenderCount() == before; ++i) pump (100);
        for (int i = 0; i < 10; ++i) pump (100);
    }
    proc.setPreviewDry (true);
    check (proc.isPreviewDry(), "bascule Avant active");
    proc.togglePreview();
    const float dryLevel = feed (0, 20, false);
    check (dryLevel > 0.05f, "Avant : la source seule est audible des le debut");
    proc.togglePreview();
    proc.setPreviewDry (false);
    proc.togglePreview();
    const float wetLevel = feed (0, 20, false);
    check (wetLevel < dryLevel * 0.5f, "Apres : la montee demarre bas (courbe), contrairement a la source");
    proc.togglePreview();
    RessacProcessor::getPresetFolder().getChildFile ("Essai.ressac").deleteFile();

    proc.loadPreset (4);
    // Mode Voix / Instrument : le dé-esseur n'agit qu'en mode Voix
    {
        auto hfShare = [&] (const char* presetName)
        {
            auto names = proc.getPresetNames();
            proc.loadPreset (names.indexOf (presetName));
            proc.apvts.getParameter ("deess")->setValueNotifyingHost (1.0f);
            proc.apvts.getParameter ("highcut")->setValueNotifyingHost (1.0f);
            ressac::Stereo hiss; hiss.resize (24000);
            Random rnd (7);
            float prev = 0;
            for (size_t i = 0; i < hiss.size(); ++i) { const float w = rnd.nextFloat() * 2.0f - 1.0f; hiss.l[i] = hiss.r[i] = 0.4f * (w - prev); prev = w; }   // bruit sifflant
            const int before = proc.getRenderCount();
            proc.setSource (std::move (hiss), 48000.0, "Sss");
            for (int i = 0; i < 60 && proc.getRenderCount() == before; ++i) pump (100);
            for (int i = 0; i < 10; ++i) pump (100);
            AudioBuffer<float> d; int imp = 0; double r = 0;
            proc.getDisplay (d, imp, r);
            double hf = 0, all = 0;
            for (int i = 1; i < imp; ++i) { const double a = d.getSample (0, i), b = d.getSample (0, i - 1); hf += (a - b) * (a - b); all += a * a; }
            return hf / jmax (1.0e-12, all);
        };
        const double voice = hfShare ("Voix"), instr = hfShare ("Instrument");
        printf ("      part d'aigus de la montee : Voix %.3f / Instrument %.3f\n", voice, instr);
        check ((int) proc.apvts.getRawParameterValue ("mode")->load() == 1, "preset Instrument : mode Instrument");
        check (voice < instr * 0.5, "mode Voix : le de-esseur attenue les sifflantes (moitie moins d'aigus)");
    }
    proc.loadPreset (4);
    MemoryBlock state; proc.getStateInformation (state);
    proc.loadPreset (0);
    proc.setStateInformation (state.getData(), (int) state.getSize());
    check (proc.apvts.getRawParameterValue ("fxPulse")->load() > 0.5f, "etat du projet sauvegarde / restaure");

    for (int i = 0; i < 20; ++i) pump (100);
    if (argc > 1)
    {
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        File out (argv[1]); out.deleteFile();
        FileOutputStream os (out);
        check (PNGImageFormat().writeImageToStream (img, os), "image de l'interface");
    }
    ed.reset();
    printf (fails ? "ECHECS : %d\n" : "TOUT OK\n", fails);
    return fails;
}
