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
    check (proc.apvts.getRawParameterValue ("fxPulse")->load() > 0.5f && (int) proc.apvts.getRawParameterValue ("length")->load() == 3, "prereglage d'usine applique");
    RessacProcessor::getPresetFolder().getChildFile ("Essai.ressac").deleteFile();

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
