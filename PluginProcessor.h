#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <vector>
#include "IRLibrary.h"
#include "thirdparty/tone3000/IrTail.h"

// ============================================================================
// IMPULSE (NINE HANDS | DSP) : chargeur de reponses impulsionnelles (IR) double A / B
// pour amplis guitare et basse.
// Moteur repris des references open source :
//  - TONE3000 plugin (MIT) : juce::dsp::Convolution partitionnee sans latence,
//    normalisation a energie unite + pad de -18 dB pour les IR de baffle (< 1 s),
//    pas de pad pour les IR longues (reverb), IR mono ou stereo vraie.
//  - NAM / AudioDSPTools (MIT) : loi de gain -18 dB, IR conservee brute pour
//    etre re-echantillonnee a chaque changement de frequence de l'hote.
// Ameliorations : re-echantillonnage sinc fenetre (Kaiser) au lieu de l'interpolation
// cubique (NAM) / ResamplingAudioSource (JUCE), suppression du silence de fin
// seulement (le debut est garde pour ne pas casser l'alignement de phase A / B).
// ============================================================================

struct IRInfo
{
    bool loaded = false;           // une IR est chargee dans ce slot
    bool fromEmbedded = false;     // fichier introuvable : copie enregistree dans le projet / preset
    juce::String name, path, error;
    double fileRate = 0.0, lengthMs = 0.0;
    int bits = 0, channels = 0;
    bool isFloat = false, isLong = false;
    float normDb = 0.0f;           // gain de normalisation applique (dB)
    float alignMs = 0.0f;          // retard ajoute par l'alignement automatique (ms, 0 = aucun)
    bool minPhase = false;         // IR convertie en phase minimale
    double usedMs = 0.0;           // longueur effectivement utilisee (ms, apres la limite de longueur)
    bool limited = false;          // IR raccourcie par le reglage IR Length
    std::vector<float> peakMin, peakMax;   // forme d'onde pour l'affichage (-1..1, normalisee a la crete)
};

class NhdReaperHost;

class ImpulseProcessor : public juce::AudioProcessor,
                         public juce::VST3ClientExtensions,
                         private juce::Timer
{
public:
    // ---- mode « stack » (NhdStack.h) : REAPER se fait reconnaitre ici ; Ampire affiche alors cet Impulse sous lui
    juce::VST3ClientExtensions* getVST3ClientExtensions() override { return this; }
    void setIHostApplication (Steinberg::FUnknown*) override;
    void* reaperTrack() const;            // MediaTrack* de REAPER (nullptr hors REAPER)

    ImpulseProcessor();
    ~ImpulseProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Impulse"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return tailSeconds.load(); }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---------------------------------------------------------------- IR slots (jamais depuis le thread audio)
    static constexpr int numSlots = 2;
    bool loadIR (int slot, const juce::File& file);          // charge un fichier wav / aif / flac
    void clearIR (int slot);
    void stepIR (int slot, int dir);                         // IR precedente / suivante du meme dossier
    IRInfo getInfo (int slot) const;
    juce::uint32 getInfoVersion() const { return infoVersion.load(); }
    static bool isIRFile (const juce::File& f);
    juce::File lastFolder;                                   // dernier dossier ouvert (bouton dossier)
    juce::File startFolder (int slot) const;                 // dossier de l'IR du slot, sinon dossier des IR par defaut, sinon le dernier

    // ---------------------------------------------------------------- presets (fichiers .impulse)
    static juce::File presetFolder();
    juce::StringArray getPresetNames() const;
    juce::String getPresetName() const { return presetName; }
    bool isPresetDirty() const;
    bool loadPreset (const juce::String& name);
    bool savePreset (const juce::String& name);
    bool deletePreset (const juce::String& name);
    bool exportPreset (const juce::File& file);              // fichier .impulse n'importe ou (IR comprises)
    bool importPreset (const juce::File& file);              // copie dans le dossier des presets puis chargement
    void stepPreset (int dir);
    void initPreset();
    juce::uint32 getPresetVersion() const { return presetVersion.load(); }

    // ---------------------------------------------------------------- reglages du moteur (menu Settings, enregistres avec le projet et les presets)
    bool getAutoAlign() const { return autoAlign.load(); }
    bool getMinPhase() const { return minPhase.load(); }
    int  getLengthMs() const { return lengthMs.load(); }     // 0 = IR entiere
    int  getCutSlope() const { return cutSlope.load(); }     // 12 ou 24 dB/octave
    void setAutoAlign (bool);
    void setMinPhase (bool);
    void setLengthMs (int);
    void setCutSlope (int);
    float getAlignQuality() const { return alignQuality.load(); }   // correlation A / B au calage (-1..1, < 0 : polarites opposees)
    bool polarityOpposed() const { return polarityWarning.load(); } // A et B s'annulent : bouton de phase a inverser
    bool exportBlend (const juce::File& file, juce::String& error);  // melange A + B ecrit en une seule IR (.wav)

    // ---------------------------------------------------------------- reponse en frequence (affichage, thread de messages)
    static constexpr int numRespPoints = 192;                        // 20 Hz - 20 kHz, echelle log
    static float respFreq (int i) { return 20.0f * std::pow (1000.0f, (float) i / (float) (numRespPoints - 1)); }
    // dB de A, de B et du melange tels qu'entendus (niveaux, MIX, phase, alignement, VARIPHI, LOW / HIGH CUT) ; vide si absent
    void getResponses (std::vector<float>& dbA, std::vector<float>& dbB, std::vector<float>& dbMix) const;
    std::atomic<bool> freqView { false };                            // ecrans : forme d'onde (false) ou reponse en frequence

    // ---------------------------------------------------------------- fader (dB) <-> position 0..1
    static float faderPosToDb (float pos);      // -100 = -inf
    static float faderDbToPos (float db);
    static float faderPosToGain (float pos);
    static constexpr float faderDefaultPos = 7.0f / 9.0f;   // 0 dB

    // ---------------------------------------------------------------- MIDI Learn (clic droit)
    enum LearnType { learnContinuous, learnToggle, learnTrigger };
    struct LearnDef { const char* id; const char* name; int type; };
    enum { lMix, lOverload, lVariphi, lGainA, lGainB,               // continus
           lMuteA, lMuteB, lPhaseA, lPhaseB, lActive,               // bascules
           lPrevA, lNextA, lPrevB, lNextB, lPrevPreset, lNextPreset, // impulsions
           numLearn };
    static constexpr int numParamLearn = lActive + 1;   // commandes reliees a un parametre (file anti-gel)
    static const LearnDef& learnDef (int i);
    std::atomic<int> ccMap[numLearn];
    std::atomic<int> noteMap[numLearn];
    std::atomic<int> learnTarget { -1 };
    std::atomic<int> lastLearned { -1 };
    std::atomic<bool> toggleMomentary { false };   // footswitch momentane : chaque appui inverse
    void resetMidiMap();
    void clearLearn (int i);
    juce::String learnAssignText (int i) const;

    std::atomic<juce::uint32> accentColour { 0xff4fc3f7 };   // couleur d'accent de l'interface (nuancier)
    std::atomic<int> uiScaleIdx { -1 };    // taille choisie au menu de cette instance (-1 = taille par defaut), pas enregistree avec le projet

private:
    // bibliotheque d'IR gardee en vie tant que le plugin est charge (sinon detruite a la fermeture de la fenetre)
    juce::SharedResourcePointer<CaptureLibrary> irLibraryKeepAlive;
    std::unique_ptr<NhdReaperHost> reaperHost;   // REAPER (mode stack)
    int stackId = 0;
    void stackRegister();
    void stackUnregister();

public:

    juce::AudioProcessorValueTreeState apvts;

private:
    struct Slot
    {
        juce::AudioBuffer<float> raw;      // IR telle que lue (fin silencieuse retiree), sans gain
        double rawRate = 0.0;
        IRInfo info;
        float normGain = 1.0f;             // normalisation (energie unite), sans le pad
        juce::AudioBuffer<float> base;     // IR prete (phase min., longueur, frequence de l'hote, gain), sans alignement
        double delay = 0.0;                // retard d'alignement applique (echantillons de l'hote)
        double sentDelay = -1.0;           // dernier retard envoye au moteur de convolution
        std::vector<std::complex<float>> resp;   // reponse en frequence du noyau envoye (affichage)
        bool dirty = true;                 // noyau a renvoyer au moteur
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void timerCallback() override;          // 60 Hz, thread de messages : tous les appels a l'hote
    void handleMidi (const juce::MidiBuffer&);
    void buildBase (int slot);               // (slotLock) phase min., longueur, re-echantillonnage, gain
    void refreshKernels (int rebuild);       // rebuild : -1 = aucun, 0 / 1 = ce slot, 2 = les deux ; puis alignement et envoi
    void sendKernel (int slot, juce::AudioBuffer<float>&& kernel);
    bool setSlotData (int slot, juce::AudioBuffer<float>&& data, double rate, const juce::String& name,
                      const juce::String& path, int bits, bool isFloat, double fileLengthMs, bool embedded);
    std::unique_ptr<juce::XmlElement> buildStateXml (bool embedIRs) const;
    void applyStateXml (const juce::XmlElement&);
    juce::String snapshotString() const;     // pour savoir si le preset a ete modifie
    void updateTail();


    // ---- convolution
    juce::dsp::ConvolutionMessageQueue convQueue { 64 };
    std::unique_ptr<juce::dsp::Convolution> conv[numSlots];            // tete de l'IR (1024 premiers echantillons)
    // queue des IR longues (au-dela de 1024 echantillons) : convoluee sur son propre thread (IrTail, TONE3000)
    std::unique_ptr<IrTail> irTail[numSlots];
    juce::dsp::Convolution* tailConv[numSlots] {};                    // moteur de la queue (possede par irTail)
    std::atomic<bool> tailOn[numSlots];                               // la queue de l'IR chargee existe
    bool tailWasOn[numSlots] {};                                      // thread audio : detection de l'activation
    Slot slots[numSlots];
    juce::CriticalSection slotLock;          // thread de messages / chargement / prepareToPlay (jamais l'audio)
    std::atomic<bool> hasIR[numSlots];
    std::atomic<juce::uint32> infoVersion { 1 };
    std::atomic<double> tailSeconds { 0.0 };
    double hostRate = 44100.0;
    int maxBlock = 512;
    bool lastNormalize = true;

    // ---- DSP
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd> delayA { 1024 }, delayB { 1024 };
    juce::AudioBuffer<float> dryBuf, passBuf, bufA, bufB;
    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        float z1[2] = {}, z2[2] = {};
        float process (float x, int c) { const float y = b0 * x + z1[c]; z1[c] = b1 * x - a1 * y + z2[c]; z2[c] = b2 * x - a2 * y; return y; }
        void reset() { z1[0] = z1[1] = z2[0] = z2[1] = 0; }
    };
    static void setHighPass (Biquad&, double fc, double sr, double q = 0.70710678);
    static void setLowPass (Biquad&, double fc, double sr, double q = 0.70710678);
    Biquad hpf, lpf, hpf2, lpf2;             // 2e etage : pente de 24 dB/octave (Butterworth 4e ordre)
    int lastSlope = 12;
    float lastLow = -1.0f, lastHigh = -1.0f;
    float dcX[2] = {}, dcY[2] = {}, adaaX[2] = {};
    // lissage 2 poles des commandes (pedale d'expression sans saccades)
    struct Smooth2 { float a = 0, b = 0; float k = 0.01f; void set (float v) { a = b = v; } float next (float t) { a += k * (t - a); b += k * (a - b); return b; } };
    Smooth2 smVar, smGA, smGB, smDryW, smActive;
    float osK = 0.01f;
    float overOs = 0.0f, overOs2 = 0.0f;

    std::atomic<float> *pActive, *pMix, *pOverload, *pVariphi, *pGainA, *pGainB, *pMuteA, *pMuteB,
                       *pPhaseA, *pPhaseB, *pLowCut, *pHighCut, *pNormalize, *pSpread;
    Smooth2 smSpread;

    // ---- reglages du moteur
    std::atomic<bool> autoAlign { true }, minPhase { false };
    std::atomic<int> lengthMs { 0 }, cutSlope { 12 };
    std::atomic<float> alignQuality { 0.0f };
    std::atomic<bool> polarityWarning { false };

    // ---- anti-gel : MIDI (thread audio) -> parametres (timer)
    std::atomic<float> pendingValue[numParamLearn];
    std::atomic<bool>  pendingSet[numParamLearn];
    std::atomic<float>* queuedPtr[numParamLearn] {};
    std::atomic<int> pendingTrigger { 0 };         // bits : 1 << (i - lPrevA)
    bool ccHeld[numLearn] {};
    int ccMin[numLearn], ccMax[numLearn];          // course apprise de la pedale d'expression
    int msb[32] {};                                // CC 14 bits (MSB 0-31 + LSB 32-63)

    // ---- presets
    juce::String presetName;
    juce::String presetSnapshot;
    std::atomic<juce::uint32> presetVersion { 1 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ImpulseProcessor)
};
