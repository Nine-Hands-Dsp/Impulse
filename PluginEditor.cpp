#include "PluginEditor.h"
#include <BinaryData.h>
#include "WigaWindowSize.h"
#include "ColourPicker.h"
#include "MenuStyle.h"
#include "IRLibrary.h"

// ============================================================================
// IMPULSE - interface v005 (maquette Impulse_Design_Mockup_v005, rendu realiste 3600 x 1440, nov. 2026)
// Repere de dessin = pixels du rendu (3600 x 1440). Le fond (plaque, ecrans, boutons, etiquettes, graduations,
// logos, ombres) est une image ; le plugin dessine par-dessus ce qui bouge : potards (couronne qui tourne),
// jauges, faders, formes d'onde, noms, preset, etats des boutons. Fenetre par defaut (« 60 % ») : 747 x 299.
// ============================================================================
namespace
{
    constexpr int kW = 3600, kH = 1440;
    constexpr float kVisX = 0.0f, kVisY = 0.0f, kVisW = 3600.0f, kVisH = 1440.0f;
    constexpr int kWin = 747, kWinH = 299;      // taille de la fenetre « 60 % » (meme largeur qu'Ampire)
    const float kScales[3] = { 1.0f, 1.25f, 5.0f / 3.0f };   // 60 % (defaut) / 75 % / 100 %
    constexpr float U = 3600.0f / 1876.0f;      // tailles reprises de l'ancienne interface (repere 1876)

    namespace col
    {
        const juce::Colour outer   (0xff000000), nameBox (0xff181818), nameBoxLo (0xff111111),
                           btnHi   (0xff4a4a4a), btnLo (0xff262626), btnEdge (0xff0b0b0b),
                           waveTop (0xff0e0e0e), waveBot (0xff161616), grid (0xff232425),
                           label   (0xffd2d2d2), text (0xffececec), info (0xffd4d4d4), dim (0xff8a8a8a),
                           knobTrack (0xff141414), letter (0xff1c1c1c), tick (0xff4a4a4a), tickTxt (0xffcfcfcf),
                           icon    (0xffe4e4e4), err (0xffe0705a);
        // couleur d'accent (nuancier) : reprise du processeur au debut de chaque paint (une couleur par instance)
        juce::Colour accent (ImpulseSettings::kDefaultAccent);
    }

    // ---- polices (Inter, OFL) incluses dans le plugin
    struct Fonts
    {
        juce::Typeface::Ptr semi, bold, medium;
        Fonts()
        {
            semi   = juce::Typeface::createSystemTypefaceFor (BinaryData::InterSemiBold_otf, BinaryData::InterSemiBold_otfSize);
            bold   = juce::Typeface::createSystemTypefaceFor (BinaryData::InterBold_otf,     BinaryData::InterBold_otfSize);
            medium = juce::Typeface::createSystemTypefaceFor (BinaryData::InterMedium_otf,   BinaryData::InterMedium_otfSize);
        }
        static const Fonts& get() { static const Fonts& f = *new Fonts(); return f; }   // jamais detruit (voir plus bas)
    };
    juce::Font fSemi (float h)   { return juce::Font (juce::FontOptions (Fonts::get().semi).withHeight (h)); }
    juce::Font fBold (float h)   { return juce::Font (juce::FontOptions (Fonts::get().bold).withHeight (h)); }
    juce::Font fMedium (float h) { return juce::Font (juce::FontOptions (Fonts::get().medium).withHeight (h)); }
    // noms de fichiers : sans les alternatives contextuelles d'Inter (sinon « 4x12 » s'affiche « 4×12 »)
    juce::Font fName (float h)
    {
        auto f = fMedium (h);
        f.setFeatureSetting ({ juce::FontFeatureTag ("calt"), juce::FontFeatureSetting::featureDisabled });
        return f;
    }

    // ---- images du design v005 (BinaryData)
    struct Art
    {
        juce::Image bg, knobCenter, knobCrown, knobReflect, btn120Down, btn100Down, thumb;
        std::unique_ptr<juce::Drawable> icPower, icList, icPrev, icNext, icSave, icGear, icMute, icPhase;
        static std::unique_ptr<juce::Drawable> svg (const void* d, int n) { return juce::Drawable::createFromImageData (d, (size_t) n); }
        Art()
        {
            bg          = juce::ImageCache::getFromMemory (BinaryData::bg_png, BinaryData::bg_pngSize);
            knobCenter  = juce::ImageCache::getFromMemory (BinaryData::knob_center_png, BinaryData::knob_center_pngSize);
            knobCrown   = juce::ImageCache::getFromMemory (BinaryData::knob_crown_png, BinaryData::knob_crown_pngSize);
            knobReflect = juce::ImageCache::getFromMemory (BinaryData::knob_reflect_png, BinaryData::knob_reflect_pngSize);
            btn120Down  = juce::ImageCache::getFromMemory (BinaryData::btn120_down_png, BinaryData::btn120_down_pngSize);
            btn100Down  = juce::ImageCache::getFromMemory (BinaryData::btn100_down_png, BinaryData::btn100_down_pngSize);
            thumb       = juce::ImageCache::getFromMemory (BinaryData::thumb_png, BinaryData::thumb_pngSize);
            icPower = svg (BinaryData::ico_power_svg, BinaryData::ico_power_svgSize);
            icList  = svg (BinaryData::ico_list_search_svg, BinaryData::ico_list_search_svgSize);
            icPrev  = svg (BinaryData::ico_prev_svg, BinaryData::ico_prev_svgSize);
            icNext  = svg (BinaryData::ico_next_svg, BinaryData::ico_next_svgSize);
            icSave  = svg (BinaryData::ico_save_svg, BinaryData::ico_save_svgSize);
            icGear  = svg (BinaryData::ico_gear_svg, BinaryData::ico_gear_svgSize);
            icMute  = svg (BinaryData::ico_mute_svg, BinaryData::ico_mute_svgSize);
            icPhase = svg (BinaryData::ico_phase_svg, BinaryData::ico_phase_svgSize);
        }
        static const Art& get() { static Art a; return a; }
    };
    // icone (carre de 100 unites centre) dessinee centree en c, d'une couleur donnee
    void drawIcon (juce::Graphics& g, const juce::Drawable* d, juce::Point<float> c, float size, juce::Colour colour)
    {
        if (d == nullptr) return;
        auto cp = d->createCopy();
        cp->replaceColour (juce::Colour (0xffe8e8e8), colour);
        // les SVG ont une viewBox -50..50 (marges comprises) : echelle fixe, pas d'ajustement aux traces
        cp->draw (g, 1.0f, juce::AffineTransform::scale (size / 100.0f).translated (c.x, c.y));   // viewBox -50..50 centree sur 0
    }
    // image d'un element (ombre comprise) centree en c, a sa taille en pixels du rendu
    void drawArt (juce::Graphics& g, const juce::Image& im, juce::Point<float> c)
    {
        if (! im.isValid()) return;
        g.drawImage (im, juce::Rectangle<float> ((float) im.getWidth(), (float) im.getHeight()).withCentre (c));
    }

    // ---- geometrie (pixels du rendu 3600 x 1440, maquette v005)
    const juce::Rectangle<float> rFrame (0, 0, (float) kW, (float) kH);
    const juce::Rectangle<float> rCard[2]  = { { 58, 537, 1448, 811 }, { 2094, 537, 1448, 811 } };     // ecrans A / B (faders compris)
    const juce::Rectangle<float> rLower[2] = { { 58, 537, 1448, 811 }, { 2094, 537, 1448, 811 } };
    const juce::Rectangle<float> rWave[2]  = { { 58, 537, 1094, 811 }, { 2448, 537, 1094, 811 } };     // partie forme d'onde
    const juce::Rectangle<float> rWaveIn[2] = { { 70, 549, 1070, 787 }, { 2460, 549, 1070, 787 } };
    constexpr float kCardDx = 2036.0f, kStripDx = 942.0f;
    const juce::Rectangle<float> rName (58, 312.5f, 986, 120);
    const juce::Rectangle<float> rFolder (1078, 312.5f, 120, 120), rPrev (1232, 312.5f, 120, 120), rNext (1386, 312.5f, 120, 120);
    const juce::Rectangle<float> rMute (1203, 571, 100, 100), rPhase (1355, 571, 100, 100);
    constexpr float kFaderX = 1329.0f, kFaderTop = 740.5f, kFaderBot = 1243.5f, kSlotTop = 704.0f, kSlotBot = 1280.0f;
    constexpr float kKnobX = 1800.0f, kKnobR = 85.0f, kGaugeR = 101.5f;
    const float kKnobY[3] = { 466.5f, 810.0f, 1153.5f };
    const juce::Rectangle<float> rPreset (2271, 58, 963, 120), rSave (3268, 58, 120, 120), rGear (3422, 58, 120, 120);
    const juce::Rectangle<float> rStatus (740, 86, 1500, 72);
    const juce::Point<float> kPower (118.0f, 121.76f);
    const juce::Rectangle<float> rPower (68, 72, 100, 100);

    juce::Rectangle<int> toInt (juce::Rectangle<float> r) { return r.getSmallestIntegerContainer(); }

    // bouton en relief (metal sombre) : degrade, bord sombre, liseré clair en haut, ombre portee
    void drawButtonBg (juce::Graphics& g, juce::Rectangle<float> r, bool pressed, bool hover, float radius = 8.0f)
    {
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (r.translated (0, 3.0f).expanded (1.0f), radius + 1.0f);
        const float hb = hover && ! pressed ? 0.07f : 0.0f;
        juce::ColourGradient gr ((pressed ? col::btnLo : col::btnHi).brighter (hb), r.getX(), r.getY(),
                                 (pressed ? col::btnHi.darker (0.2f) : col::btnLo).brighter (hb), r.getX(), r.getBottom(), false);
        g.setGradientFill (gr);
        g.fillRoundedRectangle (r, radius);
        g.setColour (juce::Colours::white.withAlpha (pressed ? 0.04f : 0.14f));
        g.drawLine (r.getX() + radius, r.getY() + 1.5f, r.getRight() - radius, r.getY() + 1.5f, 1.5f);
        g.setColour (col::btnEdge.withAlpha (0.95f));
        g.drawRoundedRectangle (r.reduced (1.0f), radius, 2.2f);
    }

    // bouton facon Ampire (releve sur son fond) : contour noir, face plate, filet blanc en haut, ombre douce dessous
    void drawAmpireBtn (juce::Graphics& g, juce::Rectangle<float> r, bool pressed, bool hover)
    {
        const float u = r.getHeight() / 94.0f, rad = 11.0f * u;
        for (int i = 6; i >= 1; --i)
        {
            g.setColour (juce::Colours::black.withAlpha (0.07f));
            g.fillRoundedRectangle (r.translated (0, (float) i * 1.6f * u).expanded (0.5f * (float) i * u), rad);
        }
        g.setColour (juce::Colour (0xff030303));
        g.fillRoundedRectangle (r, rad);
        auto f = r.reduced (4.5f * u);
        if (pressed) f = f.translated (0, 1.0f * u);
        const float lift = hover && ! pressed ? 0.05f : 0.0f;
        juce::ColourGradient face (juce::Colour (0xff2f2f2f).brighter (lift), 0, f.getY(), juce::Colour (0xff2a2a2a).brighter (lift), 0, f.getBottom(), false);
        face.addColour (0.45, juce::Colour (0xff343434).brighter (lift));
        if (pressed) face = juce::ColourGradient (juce::Colour (0xff232323), 0, f.getY(), juce::Colour (0xff272727), 0, f.getBottom(), false);
        g.setGradientFill (face);
        g.fillRoundedRectangle (f, rad - 4.0f * u);
        // filet clair du haut (s'efface aux coins)
        juce::ColourGradient hl (juce::Colours::white.withAlpha (0.0f), f.getX(), 0, juce::Colours::white.withAlpha (0.0f), f.getRight(), 0, false);
        const float a = pressed ? 0.35f : 0.95f;
        hl.addColour (0.10, juce::Colours::white.withAlpha (a)); hl.addColour (0.90, juce::Colours::white.withAlpha (a));
        g.setGradientFill (hl);
        g.fillRect (f.getX() + 3.0f * u, f.getY() + 0.5f * u, f.getWidth() - 6.0f * u, 3.0f * u);
        // bord gauche legerement eclaire, bord droit un peu plus sombre
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.fillRect (f.getX() + 0.5f * u, f.getY() + 6.0f * u, 4.0f * u, f.getHeight() - 12.0f * u);
        g.setColour (juce::Colours::black.withAlpha (0.18f));
        g.fillRect (f.getRight() - 4.0f * u, f.getY() + 6.0f * u, 3.5f * u, f.getHeight() - 12.0f * u);
    }

    // cadre creuse (nom de l'IR, menu des presets)
    void drawInset (juce::Graphics& g, juce::Rectangle<float> r, float radius = 8.0f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillRoundedRectangle (r.translated (0, 1.5f).expanded (1.0f), radius + 1.0f);
        juce::ColourGradient gr (col::nameBox, 0, r.getY(), col::nameBoxLo, 0, r.getBottom(), false);
        g.setGradientFill (gr);
        g.fillRoundedRectangle (r, radius);
        g.setColour (juce::Colours::black.withAlpha (0.85f));
        g.drawRoundedRectangle (r.reduced (1.0f), radius, 2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawLine (r.getX() + radius, r.getY() + 3.5f, r.getRight() - radius, r.getY() + 3.5f, 3.0f);
    }

    // 2e ligne : traitements du moteur (phase minimale, longueur limitee, alignement automatique)
    juce::String formatEngine (const IRInfo& i)
    {
        juce::StringArray t;
        if (i.minPhase) t.add ("Min Phase");
        if (i.limited) t.add ("Length " + juce::String ((int) std::lround (i.usedMs)) + "ms");
        if (i.alignMs > 0.0005f) t.add ("Aligned +" + juce::String (i.alignMs, 2) + "ms");
        return t.joinIntoString (" | ");
    }

    juce::String formatInfo (const IRInfo& i)
    {
        juce::String s;
        s << (i.lengthMs >= 1000.0 ? juce::String (i.lengthMs / 1000.0, 2) + "s" : juce::String ((int) std::lround (i.lengthMs)) + "ms");
        juce::String k = juce::String (i.fileRate / 1000.0, 1);
        if (k.endsWith (".0")) k = k.dropLastCharacters (2);
        s << " | " << k << "kHz | " << i.bits << "-bit" << (i.isFloat ? " float" : "") << " | " << (i.channels > 1 ? "stereo" : "mono");
        if (i.fromEmbedded) s << " | saved copy";
        return s;
    }
}

static void showContextMenu (juce::Component& c, int learnIdx);
static void showGearMenu (juce::Component& c);
static void addSizeItems (juce::PopupMenu& m, juce::Component& c);
static bool handleSizeChoice (int r, juce::Component* c);
static bool handleLearnChoice (int r, ImpulseProcessor* p);
static juce::String assignText (ImpulseProcessor& p, int i);

// ============================================================================ commandes de base
struct LearnBlink
{
    // contour accent clignotant pendant le MIDI Learn de cette commande
    static bool shown (ImpulseProcessor& p, int idx)
    {
        return idx >= 0 && p.learnTarget.load() == idx && (juce::Time::getMillisecondCounter() / 250) % 2 == 0;
    }
    static void draw (juce::Graphics& g, juce::Rectangle<float> r, float radius)
    {
        g.setColour (col::accent);
        g.drawRoundedRectangle (r.reduced (2.0f), radius, 4.0f);
    }
};

class ParamControl : public juce::Component
{
public:
    ParamControl (ImpulseProcessor& p, const char* paramId, int learn)
        : proc (p), param (*p.apvts.getParameter (paramId)), learnIdx (learn),
          attachment (param, [this] (float) { repaint(); if (onValue) onValue(); }, nullptr)
    {
        attachment.sendInitialUpdate();
    }
    void useAccent() const { col::accent = juce::Colour (proc.accentColour.load()); }
    float norm() const { return param.getValue(); }
    float value() const { return param.convertFrom0to1 (param.getValue()); }
    void setNorm (float n) { attachment.setValueAsPartOfGesture (param.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, n))); }
    std::function<void()> onValue;
    ImpulseProcessor& proc;
    juce::RangedAudioParameter& param;
    int learnIdx;
    juce::ParameterAttachment attachment;
};

// ---- potard (MIX / OVERLOAD / VARIPHI)
// La couronne crantee, tournee par a-coups de quelques degres (glisser la souris), semblait tourner a l'envers
// (effet stroboscopique, « roue de diligence »). Comme une vraie couronne qui tourne, elle est dessinee avec un flou de
// mouvement sur l'angle parcouru depuis l'image precedente, puis redevient nette 70 ms apres l'arret. Le repere reste net.
class Knob : public ParamControl, private juce::Timer
{
public:
    Knob (ImpulseProcessor& p, const char* id, int learn, bool bipolarIn) : ParamControl (p, id, learn), bipolar (bipolarIn) {}

    void paint (juce::Graphics& g) override
    {
        useAccent();
        // composant centre sur le potard ; ombre portee et anneau de jauge dans le fond
        const juce::Point<float> c ((float) getWidth() * 0.5f, (float) getHeight() * 0.5f);
        const float a0 = juce::degreesToRadians (-135.0f), a1 = juce::degreesToRadians (135.0f);
        const float n = norm(), ang = a0 + n * (a1 - a0);
        const auto& art = Art::get();

        // jauge (accent) : depuis le debut, ou depuis le centre pour MIX
        const float from = bipolar ? 0.0f : a0;
        if (std::abs (ang - from) > 0.01f)
        {
            juce::Path v; v.addCentredArc (c.x, c.y, kGaugeR, kGaugeR, 0.0f, juce::jmin (from, ang), juce::jmax (from, ang), true);
            g.setColour (col::accent);
            g.strokePath (v, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        const juce::Point<float> dot (c.x + kGaugeR * std::sin (ang), c.y - kGaugeR * std::cos (ang));
        g.setColour (juce::Colours::white);
        { const float r = 7.0f * 0.65f; g.fillEllipse (dot.x - r, dot.y - r, 2.0f * r, 2.0f * r); }   // diode du repere (-35 %)

        // potard : centre fixe, couronne crantee qui tourne, reflet statique par-dessus
        const auto kr = juce::Rectangle<float> (2.0f * kKnobR, 2.0f * kKnobR).withCentre (c);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (crownLayer (g, ang), kr);

        // valeur au centre (MIX : valeur + cote dominant « 50A », « 30B », « 0 » au centre)
        const int v = (int) std::lround (value());
        const juce::String txt = bipolar && v != 0 ? juce::String (std::abs (v)) + (v < 0 ? "A" : "B") : juce::String (v);
        g.setFont (fBold ((txt.length() >= 4 ? 60.0f : 72.0f) * 0.7f));   // valeur dans le potard (-30 %)
        const juce::Rectangle<float> tr (c.x - 90, c.y - 44, 180, 88);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawText (txt, tr.translated (2.0f, 3.0f), juce::Justification::centred);
        g.setColour (juce::Colours::white);
        g.drawText (txt, tr, juce::Justification::centred);
        if (LearnBlink::shown (proc, learnIdx)) LearnBlink::draw (g, juce::Rectangle<float> (2.0f * (kGaugeR + 14.0f), 2.0f * (kGaugeR + 14.0f)).withCentre (c), kGaugeR + 14.0f);
    }

    // centre + couronne (nette ou floutee sur l'angle parcouru) + reflet, a la resolution physique, en cache
    const juce::Image& crownLayer (juce::Graphics& g, float ang)
    {
        const auto& art = Art::get();
        const float ps = juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        const int S = juce::jmax (8, (int) std::ceil (2.0f * kKnobR * ps));
        const bool sameSize = crownCache.isValid() && crownCache.getWidth() == S;
        if (sameSize && ang == cacheAng && ! needSharp) return crownCache;
        const float from = (sameSize && ! needSharp && std::isfinite (cacheAng)) ? cacheAng : ang;
        needSharp = false; cacheAng = ang;
        crownCache = juce::Image (juce::Image::ARGB, S, S, true);
        juce::Graphics cg (crownCache);
        cg.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        const auto full = juce::Rectangle<float> ((float) S, (float) S);
        cg.drawImage (art.knobCenter, full);
        if (art.knobCrown.isValid())
        {
            const float k = (float) S / (float) art.knobCrown.getWidth();
            auto place = [&] (float a)
            {
                return juce::AffineTransform::translation (-0.5f * (float) art.knobCrown.getWidth(), -0.5f * (float) art.knobCrown.getHeight())
                           .rotated (a).scaled (k).translated (0.5f * (float) S, 0.5f * (float) S);
            };
            const int sub = juce::jlimit (1, 16, (int) std::ceil (std::abs (ang - from) / juce::degreesToRadians (0.6f)));
            if (sub <= 1) cg.drawImageTransformed (art.knobCrown, place (ang));
            else
            {
                std::vector<float> acc ((size_t) S * (size_t) S * 4, 0.0f);
                juce::Image tmp (juce::Image::ARGB, S, S, true);
                for (int i = 0; i < sub; ++i)
                {
                    tmp.clear (tmp.getBounds());
                    {
                        juce::Graphics tg (tmp);
                        tg.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
                        tg.drawImageTransformed (art.knobCrown, place (from + (ang - from) * ((float) i + 1.0f) / (float) sub));
                    }
                    const juce::Image::BitmapData bd (tmp, juce::Image::BitmapData::readOnly);
                    for (int y = 0; y < S; ++y)
                        for (int x = 0; x < S; ++x)
                        {
                            const auto* px = reinterpret_cast<const juce::PixelARGB*> (bd.getPixelPointer (x, y));
                            float* a4 = &acc[((size_t) y * (size_t) S + (size_t) x) * 4];
                            a4[0] += px->getAlpha(); a4[1] += px->getRed(); a4[2] += px->getGreen(); a4[3] += px->getBlue();
                        }
                }
                juce::Image blurred (juce::Image::ARGB, S, S, true);
                {
                    const juce::Image::BitmapData bd (blurred, juce::Image::BitmapData::writeOnly);
                    const float inv = 1.0f / (float) sub;
                    for (int y = 0; y < S; ++y)
                        for (int x = 0; x < S; ++x)
                        {
                            const float* a4 = &acc[((size_t) y * (size_t) S + (size_t) x) * 4];
                            reinterpret_cast<juce::PixelARGB*> (bd.getPixelPointer (x, y))
                                ->setARGB ((juce::uint8) std::lround (a4[0] * inv), (juce::uint8) std::lround (a4[1] * inv),
                                           (juce::uint8) std::lround (a4[2] * inv), (juce::uint8) std::lround (a4[3] * inv));   // premultiplie
                        }
                }
                cg.drawImageAt (blurred, 0, 0);
                startTimer (70);                   // redevient nette quand le potard s'arrete
            }
        }
        cg.drawImage (art.knobReflect, full);
        return crownCache;
    }
    void timerCallback() override { stopTimer(); needSharp = true; repaint(); }
    juce::Image crownCache;
    float cacheAng = std::numeric_limits<float>::quiet_NaN();
    bool needSharp = false;

public:
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { showContextMenu (*this, learnIdx); return; }
        dragging = true; startNorm = toVirtual (norm());
        attachment.beginGesture();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging) return;
        const float sens = (e.mods.isShiftDown() ? 1900.0f : 380.0f) * U;
        setNorm (fromVirtual (startNorm - (float) e.getDistanceFromDragStartY() / sens + (float) e.getDistanceFromDragStartX() / (sens * 2.0f)));
    }
    void mouseUp (const juce::MouseEvent&) override { if (dragging) attachment.endGesture(); dragging = false; }
    // double-clic n'importe ou sur le potard (valeur comprise) : retour au centre / a la valeur par defaut
    void mouseDoubleClick (const juce::MouseEvent&) override { attachment.setValueAsCompleteGesture (param.convertFrom0to1 (param.getDefaultValue())); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        const float n = norm(), next = fromVirtual (toVirtual (n) + w.deltaY * 0.06f);
        // molette : arret sur le centre quand on passe d'un cote a l'autre
        const float target = bipolar && n != 0.5f && (next - 0.5f) * (n - 0.5f) < 0.0f ? 0.5f : next;
        attachment.beginGesture(); setNorm (target); attachment.endGesture();
    }
private:
    // MIX : butee au centre. La course « virtuelle » de la souris contient une zone morte autour du centre
    // (kDetent de chaque cote) : le potard reste sur 0 le temps de la traverser, puis repart sans perdre de course.
    static constexpr float kDetent = 0.035f;
    float toVirtual (float n) const
    {
        if (! bipolar) return n;
        const float x = n - 0.5f;
        if (x == 0.0f) return 0.5f;
        return 0.5f + (x > 0 ? 1.0f : -1.0f) * (kDetent + std::abs (x) * (0.5f - kDetent) / 0.5f);
    }
    float fromVirtual (float v) const
    {
        if (! bipolar) return v;
        const float x = v - 0.5f;
        if (std::abs (x) <= kDetent) return 0.5f;
        return 0.5f + (x > 0 ? 1.0f : -1.0f) * juce::jmin (0.5f, (std::abs (x) - kDetent) * 0.5f / (0.5f - kDetent));
    }
    bool bipolar, dragging = false;
    float startNorm = 0.0f;
};

// ---- fader de niveau A / B (+12 dB a -inf)
class Fader : public ParamControl
{
public:
    using ParamControl::ParamControl;
    // le composant couvre la colonne du fader ; y du repere local = y du repere global - top
    float top = 0.0f;
    float yForNorm (float n) const { return (kFaderBot - n * (kFaderBot - kFaderTop)) - top; }

    void paint (juce::Graphics& g) override
    {
        useAccent();
        // fente et graduations dans le fond : remplissage accent sous le bouton, puis le bouton (ombre comprise)
        const float cx = (float) getWidth() * 0.5f;
        const float y = yForNorm (norm()), yB = kSlotBot - top - 10.0f;
        if (yB - y > 2.0f)
        {
            g.setColour (col::accent);
            g.fillRoundedRectangle (cx - 6.0f, y, 12.0f, yB - y, 6.0f);
        }
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        drawArt (g, Art::get().thumb, { cx, y });                 // curseur « cuvette » (plastique des boutons), ombre comprise
        g.setColour (col::accent);                                 // repere a la couleur d'accent, au fond du creux
        g.fillRoundedRectangle (juce::Rectangle<float> (76.0f, 4.0f).withCentre ({ cx, y }), 2.0f);
        if (LearnBlink::shown (proc, learnIdx)) LearnBlink::draw (g, getLocalBounds().toFloat().reduced (26.0f, 0.0f), 16.0f);
    }
    // le composant est plus large que le curseur (place pour son ombre) : seule la colonne du fader reagit a la souris
    bool hitTest (int x, int) override { return std::abs ((float) x - (float) getWidth() * 0.5f) <= 64.0f; }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { showContextMenu (*this, learnIdx); return; }
        // double-clic : retour au gain unite (0 dB) ; pas de glisser ensuite (un tremblement de la souris ne le deplace pas)
        if (e.getNumberOfClicks() > 1)
        {
            if (dragging) attachment.endGesture();
            dragging = false;
            attachment.setValueAsCompleteGesture (param.convertFrom0to1 (ImpulseProcessor::faderDefaultPos));
            return;
        }
        dragging = true; startNorm = norm();
        attachment.beginGesture();
        // clic hors du bouton : le fader saute a la position cliquee
        if (std::abs ((float) e.y - yForNorm (startNorm)) > 36.0f)
        {
            startNorm = juce::jlimit (0.0f, 1.0f, (kFaderBot - top - (float) e.y) / (kFaderBot - kFaderTop));
            setNorm (startNorm);
        }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging) return;
        const float travel = (kFaderBot - kFaderTop) * (e.mods.isShiftDown() ? 5.0f : 1.0f);
        setNorm (startNorm - (float) e.getDistanceFromDragStartY() / travel);
    }
    void mouseUp (const juce::MouseEvent&) override { if (dragging) attachment.endGesture(); dragging = false; }
    void mouseDoubleClick (const juce::MouseEvent&) override {}   // gere dans mouseDown (2e clic)
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        attachment.beginGesture(); setNorm (norm() + w.deltaY * 0.04f); attachment.endGesture();
    }
private:
    bool dragging = false;
    float startNorm = 0.0f;
};

// ---- bouton a bascule (M, phase, power)
class ToggleBtn : public ParamControl
{
public:
    enum Kind { mute, phase, power };
    ToggleBtn (ImpulseProcessor& p, const char* id, int learn, Kind k) : ParamControl (p, id, learn), kind (k) {}
    void paint (juce::Graphics& g) override
    {
        useAccent();
        const auto r = getLocalBounds().toFloat();
        const bool on = norm() > 0.5f;
        const auto& art = Art::get();
        if (kind == power)
        {
            // icone power : accent quand l'effet est actif (fond sans icone)
            const auto c = r.getCentre();
            drawIcon (g, art.icPower.get(), c.translated (2.0f, 3.0f), 100.0f, juce::Colours::black.withAlpha (0.5f));
            drawIcon (g, art.icPower.get(), c, 100.0f, on ? col::accent : col::dim);
        }
        else
        {
            // bouton du fond (relache) ; enfonce + symbole accent quand actif, leger eclaircissement au survol
            const auto c = r.getCentre();
            if (on)
            {
                g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
                drawArt (g, art.btn100Down, c);
                drawIcon (g, kind == mute ? art.icMute.get() : art.icPhase.get(), c.translated (0, 2.0f), 100.0f, col::accent);
            }
            else if (isMouseOver())
            {
                g.setColour (juce::Colours::white.withAlpha (0.05f));
                g.fillRoundedRectangle (juce::Rectangle<float> (100.0f, 100.0f).withCentre (c), 13.0f);
            }
        }
        if (LearnBlink::shown (proc, learnIdx)) LearnBlink::draw (g, juce::Rectangle<float> (100.0f, 100.0f).withCentre (r.getCentre()), 13.0f);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { showContextMenu (*this, learnIdx); return; }
        attachment.setValueAsCompleteGesture (norm() > 0.5f ? 0.0f : 1.0f);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
private:
    Kind kind;
};

// ---- bouton a icone (dossier, precedent, suivant, enregistrer, reglages)
class IconBtn : public juce::Component
{
public:
    enum Kind { folder, prev, next, save, gear };
    IconBtn (Kind k, int learn = -1) : kind (k), learnIdx (learn) {}
    std::function<void()> onClick;
    ImpulseProcessor* proc = nullptr;
    int learnIdx;
    void useAccent() const { if (proc != nullptr) col::accent = juce::Colour (proc->accentColour.load()); }

    void paint (juce::Graphics& g) override
    {
        useAccent();
        // bouton et icone dans le fond : ici seulement l'etat enfonce (image du bouton enfonce + icone) et le survol
        const auto c = getLocalBounds().toFloat().getCentre();
        const auto& art = Art::get();
        if (pressed)
        {
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            drawArt (g, art.btn120Down, c);
            const juce::Drawable* d = kind == folder ? art.icList.get() : kind == prev ? art.icPrev.get() : kind == next ? art.icNext.get()
                                    : kind == save ? art.icSave.get() : art.icGear.get();
            drawIcon (g, d, c.translated (0, 2.0f), 100.0f, juce::Colour (0xffd8d8d8));
        }
        else if (isMouseOver())
        {
            g.setColour (juce::Colours::white.withAlpha (0.05f));
            g.fillRoundedRectangle (juce::Rectangle<float> (120.0f, 120.0f).withCentre (c), 13.0f);
        }
        if (proc != nullptr && LearnBlink::shown (*proc, learnIdx)) LearnBlink::draw (g, juce::Rectangle<float> (120.0f, 120.0f).withCentre (c), 13.0f);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { showContextMenu (*this, learnIdx); return; }
        pressed = true; repaint();
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! pressed) return;
        pressed = false; repaint();
        if (getLocalBounds().contains (e.getPosition()) && onClick) onClick();
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
private:
    Kind kind;
    bool pressed = false;
};

// ============================================================================ contenu de la fenetre
// ---------------------------------------------------------------- bibliotheque d'IR (fenetre de bibliotheque d'Ampire)
static juce::LookAndFeel* menuLookFor (juce::Component* c)
{
    if (c != nullptr)
        if (auto* ed = c->findParentComponentOfClass<ImpulseEditor>()) return ed->getMenuLook();
    static auto& fallback = *new MenuStyle::MenuLnf();   // bibliotheque flottante ; jamais detruit (fermeture de REAPER)
    return &fallback;
}

// ce que la fenetre de bibliotheque attend du processeur (dans Ampire : AmpireProcessor)
struct LibHost
{
    explicit LibHost (ImpulseProcessor& p) : ip (p), library (*lib)
    {
        // la bibliotheque est commune a toutes les fenetres et recreee quand elles sont toutes fermees :
        // l'etat « deja analyse » vit dans la bibliotheque elle-meme (plus de drapeau statique)
        const auto dir = ImpulseSettings::irFolder (JucePlugin_Name);
        if (dir.isDirectory() && dir != library.getRoot()) library.setRoot (dir);
        else library.ensureScanned();
    }
    struct SlotView { CaptureMeta meta; bool fromEmbedded = false; };
    SlotView getSlotInfo (int s) const { SlotView v; const auto inf = ip.getInfo (s); v.meta.path = inf.path; v.fromEmbedded = inf.fromEmbedded; return v; }
    void loadCapture (int s, const juce::File& f)
    {
        // IR ecoute depuis TONE3000 (avant de le garder) : pas dans les recents
        if (ip.loadIR (s, f) && f.getParentDirectory() != CaptureLibrary::settingsDir().getChildFile ("Audition")) library.addRecent (f.getFullPathName());
    }
    void clearCapture (int s) { ip.clearIR (s); }
    void getStateInformation (juce::MemoryBlock& b) { ip.getStateInformation (b); }
    void setStateInformation (const void* d, int n) { ip.setStateInformation (d, n); }
    bool getLastRiff (std::vector<float>&, double&) const { return false; }     // pas de recherche par le son dans Impulse
    juce::File startFolder (int s) const { return ip.startFolder (s); }

    ImpulseProcessor& ip;
    juce::SharedResourcePointer<CaptureLibrary> lib;
    CaptureLibrary& library;
};
#include "LibraryView.h"

class ImpulseContent : public juce::Component,
                       public juce::FileDragAndDropTarget,
                       private juce::Timer
{
public:
    explicit ImpulseContent (ImpulseProcessor& p)
        : proc (p), libHost (p), library (libHost),
          power (p, "active", ImpulseProcessor::lActive, ToggleBtn::power),
          mix (p, "mix", ImpulseProcessor::lMix, true),
          over (p, "overload", ImpulseProcessor::lOverload, false),
          vari (p, "variphi", ImpulseProcessor::lVariphi, false),
          save (IconBtn::save), gear (IconBtn::gear)
    {
        setSize (kW, kH);
        setOpaque (true);

        save.proc = gear.proc = &proc;
        addAndMakeVisible (power); power.setBounds (toInt (rPower));
        addAndMakeVisible (save);  save.setBounds (toInt (rSave.expanded (24.0f)));
        addAndMakeVisible (gear);  gear.setBounds (toInt (rGear.expanded (24.0f)));
        save.onClick = [this] { presetFileMenu(); };
        gear.onClick = [this] { showGearMenu (gear); };

        Knob* knobs[3] = { &mix, &over, &vari };
        const char* names[3] = { "MIX", "OVERLOAD", "VARIPHI" };
        for (int i = 0; i < 3; ++i)
        {
            auto* k = knobs[i];
            addAndMakeVisible (*k);
            k->setBounds (toInt (juce::Rectangle<float> (2.0f * (kGaugeR + 20.0f), 2.0f * (kGaugeR + 20.0f)).withCentre ({ kKnobX, kKnobY[i] })));
            k->onValue = [this, k, name = juce::String (names[i]), i]
            {
                const int v = (int) std::lround (k->value());
                if (i == 0)
                {
                    const int b = (v + 100) / 2;
                    showStatus ("MIX   A " + juce::String (100 - b) + " %  /  B " + juce::String (b) + " %");
                }
                else if (i == 2) showStatus (name + "   " + juce::String (v) + " %   (" + juce::String (v * 0.01, 2) + " ms)");
                else showStatus (name + "   " + juce::String (v) + " %");
            };
        }

        for (int s = 0; s < 2; ++s)
        {
            const float dx = s * kCardDx, sx = s * kStripDx;
            auto& sl = slot[s];
            sl.folder = std::make_unique<IconBtn> (IconBtn::folder);
            sl.prev   = std::make_unique<IconBtn> (IconBtn::prev, s == 0 ? ImpulseProcessor::lPrevA : ImpulseProcessor::lPrevB);
            sl.next   = std::make_unique<IconBtn> (IconBtn::next, s == 0 ? ImpulseProcessor::lNextA : ImpulseProcessor::lNextB);
            sl.prev->proc = sl.next->proc = sl.folder->proc = &proc;
            for (auto* b : { sl.folder.get(), sl.prev.get(), sl.next.get() }) addAndMakeVisible (*b);
            sl.folder->setBounds (toInt (rFolder.translated (dx, 0).expanded (24.0f)));
            sl.prev->setBounds (toInt (rPrev.translated (dx, 0).expanded (24.0f)));
            sl.next->setBounds (toInt (rNext.translated (dx, 0).expanded (24.0f)));
            sl.folder->onClick = [this, s] { openLibrary (s); };
            sl.prev->onClick = [this, s] { proc.stepIR (s, -1); };
            sl.next->onClick = [this, s] { proc.stepIR (s, +1); };

            sl.mute  = std::make_unique<ToggleBtn> (proc, s == 0 ? "muteA" : "muteB", s == 0 ? ImpulseProcessor::lMuteA : ImpulseProcessor::lMuteB, ToggleBtn::mute);
            sl.phase = std::make_unique<ToggleBtn> (proc, s == 0 ? "phaseA" : "phaseB", s == 0 ? ImpulseProcessor::lPhaseA : ImpulseProcessor::lPhaseB, ToggleBtn::phase);
            addAndMakeVisible (*sl.mute);  sl.mute->setBounds (toInt (rMute.translated (sx, 0).expanded (24.0f)));
            addAndMakeVisible (*sl.phase); sl.phase->setBounds (toInt (rPhase.translated (sx, 0).expanded (24.0f)));
            sl.mute->onValue  = [this, s] { askRepaint (toInt (rWave[s])); };
            sl.phase->onValue = [this, s] { showStatus (juce::String ("PHASE ") + (s == 0 ? "A " : "B ") + (slot[s].phase->norm() > 0.5f ? "inverted" : "normal")); };

            sl.fader = std::make_unique<Fader> (proc, s == 0 ? "gainA" : "gainB", s == 0 ? ImpulseProcessor::lGainA : ImpulseProcessor::lGainB);
            sl.fader->top = kSlotTop - 40.0f;
            addAndMakeVisible (*sl.fader);
            sl.fader->setBounds (toInt ({ kFaderX + sx - 90.0f, kSlotTop - 40.0f, 180.0f, kSlotBot - kSlotTop + 80.0f }));
            sl.fader->onValue = [this, s]
            {
                const float db = ImpulseProcessor::faderPosToDb (slot[s].fader->norm());
                showStatus (juce::String ("LEVEL ") + (s == 0 ? "A   " : "B   ") + (db <= -99.0f ? juce::String ("-inf") : (db > 0 ? "+" : "") + juce::String (db, 1)) + " dB");
            };
        }

        refreshInfos();
        startTimerHz (30);
        addChildComponent (library);              // bibliotheque d'IR, au-dessus de tout
        library.setBounds (0, 0, kW, kH);
        library.onClose = [this] { askRepaint (getLocalBounds()); };
    }

    ~ImpulseContent() override = default;

    // ---------------------------------------------------------------- dessin
    void paint (juce::Graphics& g) override
    {
        useAccent();
        // anti-gel v2 : on dessine le fond deja calcule par le timer (aucun calcul lourd ici)
        lastPaintMs = juce::Time::getMillisecondCounter();
        repaintAskedMs = 0;
        g.fillAll (col::outer);
        if (bgCache.isValid())
        {
            g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
            g.drawImageTransformed (bgCache, juce::AffineTransform::scale ((float) kW / (float) bgCache.getWidth(),
                                                                           (float) kH / (float) bgCache.getHeight()));
        }
        else drawStatic (g);    // premiere image seulement, avant que le timer ait prepare le cache

        // ligne d'etat (bandeau du haut, entre le logo et le preset)
        const auto st = statusText();
        if (st.isNotEmpty())
        {
            g.setColour (proc.learnTarget.load() >= 0 ? col::accent : juce::Colour (0xffd8d8d8));
            g.setFont (fSemi (46.0f));
            g.drawText (st, rStatus, juce::Justification::centred);
        }

        // preset
        {
            const auto r = rPreset;
            const float ax = r.getX() + 72.0f, cy = r.getCentreY(), u = 1.15f;
            juce::Path up, dn;
            up.addTriangle (ax - 26 * u, cy + 8 * u, ax - 12 * u, cy - 9 * u, ax + 2 * u, cy + 8 * u);
            dn.addTriangle (ax + 4 * u, cy - 8 * u, ax + 32 * u, cy - 8 * u, ax + 18 * u, cy + 9 * u);
            g.setColour (col::accent);
            g.fillPath (up); g.fillPath (dn);
            g.setColour (col::text);
            g.setFont (fMedium (58.0f));
            juce::String name = proc.getPresetName();
            name = name.isEmpty() ? juce::String ("(Custom)") : name + (proc.isPresetDirty() ? " *" : "");
            g.drawText (name, juce::Rectangle<float> (r.getX() + 150, r.getY(), r.getWidth() - 260, r.getHeight()), juce::Justification::centredLeft, true);
            juce::Path chev;
            const float vx = r.getRight() - 62.0f, k = 1.35f;
            chev.startNewSubPath (vx - 14 * k, cy - 7 * k); chev.lineTo (vx, cy + 7 * k); chev.lineTo (vx + 14 * k, cy - 7 * k);
            g.setColour (col::accent);
            g.strokePath (chev, juce::PathStrokeType (6.0f * k * 0.75f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // slots : nom + forme d'onde
        for (int s = 0; s < 2; ++s)
        {
            const auto& inf = info[s];
            const auto nb = rName.translated (s * kCardDx, 0);
            // badge A / B
            const juce::Rectangle<float> badge (nb.getX() + 26, nb.getCentreY() - 38.0f, 84, 76);
            g.setColour (col::accent);
            g.fillRoundedRectangle (badge, 9.0f);
            g.setColour (juce::Colour (0xff0d1a22));
            g.setFont (fBold (60.0f));
            g.drawText (s == 0 ? "A" : "B", badge.translated (0, 1.0f), juce::Justification::centred);
            const auto tr = juce::Rectangle<float> (badge.getRight() + 36, nb.getY(), nb.getRight() - badge.getRight() - 56, nb.getHeight());
            const bool showErr = inf.error.isNotEmpty() && juce::Time::getMillisecondCounter() < errUntil[s];
            g.setFont (fName (58.0f));
            if (showErr) { g.setColour (col::err); g.drawFittedText (inf.error, tr.toNearestInt(), juce::Justification::centredLeft, 2, 0.8f); }
            else if (inf.loaded)
            {
                g.setColour (col::text);
                g.drawFittedText (inf.name, tr.toNearestInt(), juce::Justification::centredLeft, 2, 0.8f);
            }
            else { g.setColour (col::dim); g.drawText ("Drop an IR or click to load", tr, juce::Justification::centredLeft, true); }
            if (dropHover == s) { g.setColour (col::accent.withAlpha (0.8f)); g.drawRoundedRectangle (nb.reduced (3.0f), 13.0f, 5.0f); }

            // forme d'onde
            const auto wr = rWaveIn[s];
            if (inf.loaded && proc.freqView.load() && ! respMix.empty())
                drawResponse (g, s, wr);
            else if (inf.loaded && ! inf.peakMax.empty())
            {
                const bool muted = slot[s].mute->norm() > 0.5f;
                g.saveState();
                g.reduceClipRegion (wr.toNearestInt());
                const float cy = wr.getCentreY(), amp = wr.getHeight() * 0.45f;
                const int cols = (int) (wr.getWidth() * 0.5f);
                const int P = (int) inf.peakMax.size();
                const float x0 = wr.getX() + 10.0f, pw = (wr.getWidth() - 20.0f) / (float) cols;
                juce::Path wave;
                float lastY = cy;
                for (int x = 0; x < cols; ++x)
                {
                    const int a = x * P / cols, b = juce::jmax (a + 1, (x + 1) * P / cols);
                    float mn = 1.0f, mx = -1.0f;
                    for (int i = a; i < juce::jmin (b, P); ++i) { mn = juce::jmin (mn, inf.peakMin[(size_t) i]); mx = juce::jmax (mx, inf.peakMax[(size_t) i]); }
                    const float px = x0 + (float) x * pw;
                    const float y0 = cy - mx * amp, y1 = cy - mn * amp;
                    if (x == 0) wave.startNewSubPath (px, lastY);
                    // relie la colonne precedente puis trace l'etendue min / max de cette colonne
                    wave.lineTo (px, std::abs (lastY - y0) < std::abs (lastY - y1) ? y0 : y1);
                    wave.lineTo (px, std::abs (lastY - y0) < std::abs (lastY - y1) ? y1 : y0);
                    lastY = std::abs (lastY - y0) < std::abs (lastY - y1) ? y1 : y0;
                }
                g.setColour (col::accent.withAlpha (muted ? 0.1f : 0.25f));
                g.strokePath (wave, juce::PathStrokeType (12.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.setColour (col::accent.withAlpha (muted ? 0.3f : 1.0f));
                g.strokePath (wave, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.restoreState();
                g.setColour (col::info);
                g.setFont (fMedium (42.0f));
                g.drawText (formatInfo (inf), juce::Rectangle<float> (wr.getX() + 20, wr.getY() + 22, wr.getWidth() - 42, 56), juce::Justification::centredRight, true);
                const auto eng = formatEngine (inf);
                if (eng.isNotEmpty())
                {
                    juce::Graphics::ScopedSaveState ss (g);   // anti-scintillement : l'opacite ne passe pas aux images dessinees apres
                    g.setColour (col::accent.withAlpha (0.85f));
                    g.drawText (eng, juce::Rectangle<float> (wr.getX() + 20, wr.getY() + 72, wr.getWidth() - 42, 50), juce::Justification::centredRight, true);
                }
            }
            if (dropHover == s) { g.setColour (col::accent.withAlpha (0.6f)); g.drawRoundedRectangle (rWave[s].reduced (5.0f), 18.0f, 5.0f); }
        }
    }

    // reponse en frequence d'un slot : son IR (couleur d'accent), l'autre IR (en retrait) et le melange (blanc)
    void drawResponse (juce::Graphics& g, int s, juce::Rectangle<float> wr)
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (wr.toNearestInt());
        const auto& mine = s == 0 ? respA : respB;
        const auto& other = s == 0 ? respB : respA;
        const int P = ImpulseProcessor::numRespPoints;
        float top = -200.0f;
        for (const std::vector<float>* v : { &mine, (const std::vector<float>*) &respMix })
            for (int i = 0; i < (int) v->size(); ++i)
                if (ImpulseProcessor::respFreq (i) >= 60.0f && ImpulseProcessor::respFreq (i) <= 12000.0f) top = juce::jmax (top, (*v)[(size_t) i]);
        top = std::ceil ((top + 4.0f) / 6.0f) * 6.0f;
        const float span = 42.0f;                                   // 42 dB affiches
        const auto plot = wr.reduced (24.0f, 30.0f).withTrimmedTop (70.0f).withTrimmedBottom (40.0f);
        auto xOf = [&] (int i) { return plot.getX() + plot.getWidth() * (float) i / (float) (P - 1); };
        auto yOf = [&] (float db) { return plot.getY() + plot.getHeight() * juce::jlimit (0.0f, 1.0f, (top - db) / span); };
        // reperes de frequence
        g.setFont (fMedium (34.0f));
        for (float f : { 100.0f, 1000.0f, 10000.0f })
        {
            const float x = plot.getX() + plot.getWidth() * std::log (f / 20.0f) / std::log (1000.0f);
            g.setColour (juce::Colours::white.withAlpha (0.06f));
            g.fillRect (x - 1.5f, plot.getY(), 3.0f, plot.getHeight());
            g.setColour (col::info.withAlpha (0.7f));
            g.drawText (f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "k" : juce::String ((int) f), juce::Rectangle<float> (x - 60, plot.getBottom() + 4, 120, 40), juce::Justification::centred);
        }
        auto curve = [&] (const std::vector<float>& v)
        {
            juce::Path p;
            for (int i = 0; i < (int) v.size(); ++i)
                if (i == 0) p.startNewSubPath (xOf (i), yOf (v[0])); else p.lineTo (xOf (i), yOf (v[(size_t) i]));
            return p;
        };
        const bool muted = slot[s].mute->norm() > 0.5f;
        if (! other.empty())
        {
            g.setColour (juce::Colours::white.withAlpha (0.16f));
            g.strokePath (curve (other), juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        if (! mine.empty())
        {
            const auto pm = curve (mine);
            g.setColour (col::accent.withAlpha (muted ? 0.1f : 0.25f));
            g.strokePath (pm, juce::PathStrokeType (12.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (col::accent.withAlpha (muted ? 0.3f : 1.0f));
            g.strokePath (pm, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        if (! respA.empty() && ! respB.empty())
        {
            g.setColour (juce::Colours::white.withAlpha (0.85f));
            g.strokePath (curve (respMix), juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setColour (col::info);
        g.setFont (fMedium (42.0f));
        const auto& inf = info[s];
        g.drawText (formatInfo (inf), juce::Rectangle<float> (wr.getX() + 20, wr.getY() + 22, wr.getWidth() - 42, 56), juce::Justification::centredRight, true);
        const auto eng = formatEngine (inf);
        if (eng.isNotEmpty())
        {
            g.setColour (col::accent.withAlpha (0.85f));
            g.drawText (eng, juce::Rectangle<float> (wr.getX() + 20, wr.getY() + 72, wr.getWidth() - 42, 50), juce::Justification::centredRight, true);
        }
        if (! respA.empty() && ! respB.empty())
        {
            g.setColour (juce::Colours::white.withAlpha (0.85f));
            g.fillRoundedRectangle (juce::Rectangle<float> (wr.getX() + 28, wr.getY() + 46, 34, 7), 3.5f);
            g.setColour (col::info);
            g.drawText ("A + B", juce::Rectangle<float> (wr.getX() + 74, wr.getY() + 22, 200, 56), juce::Justification::centredLeft, false);
        }
    }

    // fond statique : rendu v005 (plaque, ecrans, boutons, etiquettes, graduations, logos, ombres),
    // puis la grille et la grande lettre des formes d'onde
    void drawStatic (juce::Graphics& g)
    {
        g.fillAll (col::outer);
        const auto& art = Art::get();
        if (art.bg.isValid())
        {
            // fond reduit par moities successives jusqu'a la taille affichee (pas d'aliasing)
            const int target = (int) std::ceil ((float) kW * g.getInternalContext().getPhysicalPixelScaleFactor());
            if (! bgScaled.isValid() || bgScaledFor != target)
            {
                juce::Image im = art.bg;
                while (im.getWidth() >= target * 2)
                    im = im.rescaled (im.getWidth() / 2, im.getHeight() / 2, juce::Graphics::highResamplingQuality);
                bgScaled = im; bgScaledFor = target;
            }
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImage (bgScaled, rFrame);
        }
        for (int s = 0; s < 2; ++s)
        {
            const auto wr = rWave[s];
            g.saveState();
            g.reduceClipRegion (rWaveIn[s].toNearestInt());
            g.setColour (col::grid);
            for (float f : { 0.2476f, 0.405f, 0.595f, 0.745f })
                g.fillRect (wr.getX() + 10.0f, wr.getY() + wr.getHeight() * f - 1.5f, wr.getWidth() - 20.0f, 3.0f);
            g.setColour (juce::Colours::white.withAlpha (0.045f));
            g.setFont (fSemi (570.0f));
            g.drawText (s == 0 ? "A" : "B", juce::Rectangle<float> (wr.getX(), wr.getBottom() - 20.0f - 540.0f, wr.getWidth(), 640.0f), juce::Justification::centredTop);
            g.restoreState();
        }
    }

    // ---------------------------------------------------------------- souris / fichiers
    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto p = e.position;
        if (e.mods.isPopupMenu())
        {
            for (int s = 0; s < 2; ++s)
                if (rName.translated (s * kCardDx, 0).contains (p) || rWave[s].contains (p)) { showMainMenu (this, -1, s); return; }
            showMainMenu (this, -1, -1);
            return;
        }
        if (rPreset.contains (p))
        {
            if (p.x < rPreset.getX() + 120.0f) { proc.stepPreset (p.y < rPreset.getCentreY() ? -1 : +1); return; }
            presetMenu();
            return;
        }
        for (int s = 0; s < 2; ++s)
            if (rName.translated (s * kCardDx, 0).contains (p)) { openLibrary (s); return; }
        // clic dans un ecran : forme d'onde <-> reponse en frequence (apercu, active apres validation du design)
        if (kFreqViewEnabled)
            for (int s = 0; s < 2; ++s)
                if (rWaveIn[s].contains (p)) { proc.freqView = ! proc.freqView.load(); respKey.clear(); for (int k = 0; k < 2; ++k) askRepaint (toInt (rWave[k])); return; }
    }

    // bibliotheque d'IR : meme fenetre que la bibliotheque de captures d'Ampire (verre fume, Library + TONE3000)
    void openLibrary (int s) { library.open (s); }
   #if IMPULSE_TOOL
    void previewLibrary (int tab, bool signedIn) { library.previewDemo (signedIn); library.open (0); library.setTab (tab); }
   #endif
    LibraryPanel& getLibrary() { return library; }
    void setLibraryRoot (const juce::File& f) { libHost.library.setRoot (f); }

    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        for (auto& f : files) if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac") || juce::File (f).isDirectory()) return true;
        return false;
    }
    void fileDragMove (const juce::StringArray&, int x, int y) override
    {
        const int s = slotAt ({ (float) x, (float) y });
        if (s != dropHover) { dropHover = s; repaint(); }
    }
    void fileDragExit (const juce::StringArray&) override { dropHover = -1; repaint(); }
    void filesDropped (const juce::StringArray& files, int x, int y) override
    {
        int s = slotAt ({ (float) x, (float) y });
        dropHover = -1;
        if (s < 0) s = x < kW / 2 ? 0 : 1;
        juce::Array<juce::File> irs;
        for (auto& f : files)
        {
            const juce::File file (f);
            if (file.isDirectory())
            {
                for (auto& c : file.findChildFiles (juce::File::findFiles, false))
                    if (ImpulseProcessor::isIRFile (c)) irs.add (c);
            }
            else if (ImpulseProcessor::isIRFile (file)) irs.add (file);
        }
        std::sort (irs.begin(), irs.end(), [] (const juce::File& a, const juce::File& b) { return a.getFileName().compareNatural (b.getFileName()) < 0; });
        // deux fichiers deposes ensemble : le premier dans A, le second dans B
        if (irs.size() >= 2 && files.size() >= 2) { proc.loadIR (0, irs[0]); proc.loadIR (1, irs[1]); }
        else if (! irs.isEmpty()) proc.loadIR (s, irs[0]);
        repaint();
    }

    void editorResized() { resizeSettle = 4; }
    void useAccent() const { col::accent = juce::Colour (proc.accentColour.load()); }

private:
    struct SlotUI
    {
        std::unique_ptr<IconBtn> folder, prev, next;
        std::unique_ptr<ToggleBtn> mute, phase;
        std::unique_ptr<Fader> fader;
    };

    int slotAt (juce::Point<float> p) const
    {
        for (int s = 0; s < 2; ++s)
            if (rCard[s].contains (p) || rLower[s].contains (p)) return s;
        return -1;
    }

    void chooseFile (int s)
    {
        chooser = std::make_unique<juce::FileChooser> (juce::String ("Load impulse response ") + (s == 0 ? "A" : "B"),
                                                       proc.startFolder (s), "*.wav;*.aif;*.aiff;*.flac");
        juce::Component::SafePointer<ImpulseContent> sp (this);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [sp, s] (const juce::FileChooser& fc)
                              {
                                  if (sp == nullptr) return;
                                  const auto f = fc.getResult();
                                  if (f.existsAsFile()) sp->proc.loadIR (s, f);
                              });
    }

public:
    // ---------------------------------------------------------------- menu clic droit (meme presentation que les autres pedales)
    // tronc commun : en-tete, presets utilisateur, [IR du slot], Settings, MIDI, Plugin size
    // menu d'une commande : en-tete + MIDI Learn / Clear MIDI / Cancel MIDI learn
    juce::PopupMenu buildMenu (int learnIdx, int slot, juce::StringArray& names, juce::String& slotPath)
    {
        juce::PopupMenu m;
        useAccent();
        const int lt = proc.learnTarget.load();
        if (learnIdx >= 0)
        {
            const auto t = proc.learnAssignText (learnIdx);
            const juce::String name = ImpulseProcessor::learnDef (learnIdx).name;
            MenuStyle::header (m, MenuStyle::icoMix, col::accent, name, t == "none" ? juce::String ("MIDI: Not Assigned") : "MIDI: " + t);
            m.addItem (1000 + learnIdx, "MIDI Learn: " + name, true, lt == learnIdx);
            m.addItem (1100 + learnIdx, "Clear MIDI: " + name, t != "none");
            m.addItem (1200, "Cancel MIDI Learn", lt >= 0);
            return m;
        }
        MenuStyle::header (m, MenuStyle::icoParams, col::accent, "Impulse", "IR loader  v" JucePlugin_VersionString);

        // presets utilisateur (nommes) : Load user preset / Save user preset
        {
            juce::PopupMenu loadM, saveM;
            names = proc.getPresetNames();
            const auto cur = proc.getPresetName();
            loadM.addItem (500, "Init (Empty)");
            loadM.addSeparator();
            if (names.isEmpty()) loadM.addItem (590, "No preset saved yet", false);
            for (int i = 0; i < names.size() && i < 400; ++i) loadM.addItem (600 + i, names[i], true, names[i] == cur);
            loadM.addSeparator();
            NineHandsMenu::addItem (loadM, 505, "Import Preset From File...", NineHandsMenu::icoLoad);
            addSaveItems (saveM);
            m.addSubMenu ("Load User Preset", loadM);
            m.addSubMenu ("Save User Preset", saveM);
            m.addSeparator();
        }

        if (slot >= 0)
        {
            const auto inf = proc.getInfo (slot);
            slotPath = inf.path;
            m.addSectionHeader (juce::String ("IR ") + (slot == 0 ? "A" : "B") + (inf.loaded ? ": " + inf.name : juce::String()));
            m.addItem (305, "Open IR Library...");
            m.addItem (300, "Load IR File...");
            m.addItem (301, "Previous IR In Folder");
            m.addItem (302, "Next IR In Folder");
            m.addItem (303, "Show In Folder", inf.loaded && juce::File (inf.path).existsAsFile());
            m.addItem (304, "Clear", inf.loaded);
            if (inf.loaded)
                m.addItem (306, "Gain Applied: " + juce::String (inf.normDb, 1) + " dB" + (inf.isLong ? "  (Long IR / Reverb)" : "  (Cab IR)"), false);
            if (inf.loaded && proc.getAutoAlign() && proc.getInfo (1 - slot).loaded)
            {
                const auto other = proc.getInfo (1 - slot);
                const float shift = inf.alignMs > 0.0005f ? inf.alignMs : -other.alignMs;
                m.addItem (307, "Auto Align: " + (std::abs (shift) < 0.0005f ? juce::String ("Already In Time")
                                                  : (shift > 0 ? "+" : "") + juce::String (shift, 2) + " ms")
                                + "  (match " + juce::String ((int) std::lround (std::abs (proc.getAlignQuality()) * 100.0f)) + " %)", false);
            }
            if (inf.loaded && proc.polarityOpposed())
            {
                m.addItem (308, juce::CharPointer_UTF8 ("A and B are out of polarity: press \xc3\x98 on B"), false);
            }
            m.addSeparator();
        }

        auto& ap = proc.apvts;
        const bool norm = ap.getRawParameterValue ("normalize")->load() > 0.5f;
        const float low = ap.getRawParameterValue ("lowcut")->load(), high = ap.getRawParameterValue ("highcut")->load();
        juce::PopupMenu settings, lowM, highM, lenM, slopeM, spreadM;
        settings.addSectionHeader ("Engine");
        settings.addItem (1, "Normalize IRs (TONE3000 Law)", true, norm);
        settings.addItem (3001, "Auto Align A / B", true, proc.getAutoAlign());
        settings.addItem (3002, "Minimum Phase", true, proc.getMinPhase());
        {
            const int len = proc.getLengthMs();
            for (int i = 0; i < 6; ++i)
                lenM.addItem (3010 + i, kLens[i] == 0 ? juce::String ("Full") : juce::String (kLens[i]) + " ms", true, len == kLens[i]);
            settings.addSubMenu ("IR Length" + juce::String (len > 0 ? "  (" + juce::String (len) + " ms)" : ""), lenM);
        }
        settings.addSeparator();
        for (int i = 0; i < 7; ++i) lowM.addItem (10 + i, i == 0 ? juce::String ("Off") : juce::String (kLows[i]) + " Hz", true, std::abs (low - (float) kLows[i]) < 1.0f);
        for (int i = 0; i < 7; ++i) highM.addItem (20 + i, i == 0 ? juce::String ("Off") : juce::String (kHighs[i] / 1000.0, 1).replace (".0", "") + " kHz", true, std::abs (high - (float) kHighs[i]) < 10.0f);
        settings.addSubMenu ("Low Cut", lowM);
        settings.addSubMenu ("High Cut", highM);
        slopeM.addItem (3020, "12 dB / Octave", true, proc.getCutSlope() < 24);
        slopeM.addItem (3021, "24 dB / Octave", true, proc.getCutSlope() >= 24);
        settings.addSubMenu ("Filter Slope", slopeM);
        settings.addSeparator();
        {
            const float sp = ap.getRawParameterValue ("spread")->load();
            for (int i = 0; i < 5; ++i)
                spreadM.addItem (3030 + i, i == 0 ? juce::String ("Off") : juce::String (i * 25) + " %", true, std::abs (sp - (float) (i * 25)) < 0.5f);
            settings.addSubMenu ("Stereo Spread" + juce::String (sp > 0.5f ? "  (" + juce::String ((int) std::lround (sp)) + " %)" : ""), spreadM);
        }
        m.addSubMenu ("Settings", settings);
        NineHandsMenu::addItem (m, 3040, "Export Blended IR...", NineHandsMenu::icoSave, proc.getInfo (0).loaded || proc.getInfo (1).loaded);
        m.addSeparator();

        juce::PopupMenu midi;
        midi.addSectionHeader ("MIDI Learn");
        for (int k = 0; k < ImpulseProcessor::numLearn; ++k)
        {
            const int i = k == ImpulseProcessor::numLearn - 1 ? 9 : (k >= 9 ? k + 1 : k);      // Power en dernier
            const auto t = proc.learnAssignText (i);
            NineHandsMenu::addItem (midi, 1000 + i, juce::String ("Learn: ") + ImpulseProcessor::learnDef (i).name + " (" + (t == "none" ? juce::String ("Not Assigned") : t) + ")",
                                    i == 9 ? NineHandsMenu::icoSwitch : NineHandsMenu::icoMidi, true, lt == i);
        }
        midi.addSeparator();
        midi.addItem (1200, "Cancel MIDI Learn", lt >= 0);
        midi.addItem (1201, "Clear All MIDI Assignments");
        m.addSubMenu ("MIDI", midi);
        m.addSeparator();

        juce::PopupMenu sizes;
        addSizeItems (sizes, *this);
        m.addSubMenu ("Plugin Size", sizes);
        NineHandsMenu::addItem (m, 2, "Colour", NineHandsMenu::icoGlow);
        return m;
    }

    void showMainMenu (juce::Component* target, int learnIdx, int slot, bool withPresets = true)
    {
        juce::ignoreUnused (withPresets);
        juce::StringArray names;
        juce::String slotPath;
        auto m = buildMenu (learnIdx, slot, names, slotPath);
        juce::Component::SafePointer<ImpulseContent> sp (this);
        juce::Component::SafePointer<juce::Component> tp (target);
        MenuStyle::styled (m, menuLookFor (this)).showMenuAsync (menuOptions (juce::Rectangle<int> (juce::Desktop::getMousePosition(), juce::Desktop::getMousePosition()).withSize (1, 1)),
                         [sp, tp, names, slot, slotPath] (int r)
        {
            if (sp == nullptr || r == 0) return;
            auto& c = *sp;
            auto& p = c.proc;
            auto set = [&p] (const char* id, float v)
            {
                if (auto* prm = p.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v));
            };
            if (handleLearnChoice (r, &p)) return;
            if (handleSizeChoice (r, &c)) return;
            if (c.handlePresetChoice (r, names)) return;
            if (r == 305) c.openLibrary (slot);
            else if (r == 300) c.chooseFile (slot);
            else if (r == 301) p.stepIR (slot, -1);
            else if (r == 302) p.stepIR (slot, +1);
            else if (r == 303) juce::File (slotPath).revealToUser();
            else if (r == 304) p.clearIR (slot);
            else if (r == 2) { if (auto* ed = c.findParentComponentOfClass<ImpulseEditor>()) ed->openColourPicker (tp.getComponent()); }
            else if (r == 1) set ("normalize", p.apvts.getRawParameterValue ("normalize")->load() > 0.5f ? 0.0f : 1.0f);
            else if (r >= 10 && r < 17) set ("lowcut", (float) kLows[r - 10]);
            else if (r >= 20 && r < 27) set ("highcut", (float) kHighs[r - 20]);
            else if (r == 3001) { p.setAutoAlign (! p.getAutoAlign()); c.showStatus (juce::String ("AUTO ALIGN ") + (p.getAutoAlign() ? "ON" : "OFF")); }
            else if (r == 3002) { p.setMinPhase (! p.getMinPhase()); c.showStatus (juce::String ("MINIMUM PHASE ") + (p.getMinPhase() ? "ON" : "OFF")); }
            else if (r >= 3010 && r < 3016) { p.setLengthMs (kLens[r - 3010]); c.showStatus (kLens[r - 3010] == 0 ? juce::String ("IR LENGTH   Full") : "IR LENGTH   " + juce::String (kLens[r - 3010]) + " ms"); }
            else if (r == 3020 || r == 3021) { p.setCutSlope (r == 3021 ? 24 : 12); c.showStatus (r == 3021 ? "FILTER SLOPE   24 dB / Oct" : "FILTER SLOPE   12 dB / Oct"); }
            else if (r >= 3030 && r < 3035) { set ("spread", (float) ((r - 3030) * 25)); c.showStatus ("STEREO SPREAD   " + juce::String ((r - 3030) * 25) + " %"); }
            else if (r == 3040) c.exportBlend();
            else if (r == 40) { if (auto* ed = c.findParentComponentOfClass<ImpulseEditor>()) ed->chooseIRFolder(); }
            else if (r == 41) ImpulseSettings::irFolder (JucePlugin_Name).revealToUser();
            else if (r == 42) ImpulseSettings::setIrFolder (JucePlugin_Name, juce::File());
            c.repaint();
        });
    }

private:
    static constexpr int kLows[7]  = { 20, 40, 60, 80, 100, 120, 150 };
    static constexpr int kLens[6]  = { 0, 500, 200, 100, 50, 20 };
    static constexpr bool kFreqViewEnabled = false;   // ecran de reponse en frequence : en attente de validation du design
    static constexpr int kHighs[7] = { 20000, 12000, 10000, 8000, 7000, 6000, 5000 };

    // ---------------------------------------------------------------- presets (menu du haut, disquette, menu clic droit)
    juce::StringArray addPresetItems (juce::PopupMenu& m)
    {
        const auto names = proc.getPresetNames();
        const auto cur = proc.getPresetName();
        m.addItem (500, "Init (Empty)");
        m.addSeparator();
        if (names.isEmpty()) m.addItem (590, "No preset saved yet", false);
        for (int i = 0; i < names.size() && i < 400; ++i) m.addItem (600 + i, names[i], true, names[i] == cur);
        m.addSeparator();
        addPresetFileItems (m);
        return names;
    }
    void addSaveItems (juce::PopupMenu& m)
    {
        const auto cur = proc.getPresetName();
        m.addItem (502, "Save Preset As...");
        m.addItem (501, cur.isNotEmpty() ? "Save \"" + cur + "\"" : juce::String ("Save Preset"), cur.isNotEmpty());
        NineHandsMenu::addItem (m, 503, cur.isNotEmpty() ? "Delete \"" + cur + "\"" : juce::String ("Delete Preset"), NineHandsMenu::icoClear, cur.isNotEmpty());
        m.addSeparator();
        m.addItem (504, "Export Preset To File...");
        m.addItem (506, "Open Presets Folder");
    }
    void addPresetFileItems (juce::PopupMenu& m)
    {
        const auto cur = proc.getPresetName();
        m.addItem (501, cur.isNotEmpty() ? "Save \"" + cur + "\"" : juce::String ("Save Preset"), cur.isNotEmpty());
        m.addItem (502, "Save Preset As...");
        m.addItem (503, cur.isNotEmpty() ? "Delete \"" + cur + "\"" : juce::String ("Delete Preset"), cur.isNotEmpty());
        m.addSeparator();
        m.addItem (504, "Export Preset To File...");
        m.addItem (505, "Import Preset From File...");
        m.addItem (506, "Open Presets Folder");
    }
    bool handlePresetChoice (int r, const juce::StringArray& names)
    {
        const auto cur = proc.getPresetName();
        if (r == 500) proc.initPreset();
        else if (r == 501) { if (proc.savePreset (cur)) showStatus ("Preset saved: " + cur); }
        else if (r == 502) askPresetName();
        else if (r == 503) proc.deletePreset (cur);
        else if (r == 504) exportPreset();
        else if (r == 505) importPreset();
        else if (r == 506) { ImpulseProcessor::presetFolder().createDirectory(); ImpulseProcessor::presetFolder().startAsProcess(); }
        else if (r >= 600 && r - 600 < names.size()) proc.loadPreset (names[r - 600]);
        else return false;
        repaint();
        return true;
    }

    void presetMenu()
    {
        juce::PopupMenu m;
        useAccent();
        MenuStyle::header (m, MenuStyle::icoPreset, col::accent, "Presets", proc.getPresetName());
        const auto names = addPresetItems (m);
        juce::Component::SafePointer<ImpulseContent> sp (this);
        // centre sur la case du preset
        auto* look = menuLookFor (this);
        const auto at = NineHandsWindow::centredOn (m, look != nullptr ? *look : getLookAndFeel(), localAreaToGlobal (toInt (rPreset)));
        MenuStyle::styled (m, look).showMenuAsync (menuOptions (at.getTargetScreenArea()).withMinimumWidth (at.getMinimumWidth()),
                         [sp, names] (int r) { if (sp != nullptr) sp->handlePresetChoice (r, names); });
    }

    // menus a la taille normale, comme sur toutes les pedales : l'echelle vient de la fenetre du plugin
    // (pas du contenu reduit par setTransform), la position reste celle du clic / du bouton
    juce::PopupMenu::Options menuOptions (juce::Rectangle<int> screenArea)
    {
        juce::Component* ed = getParentComponent();
        return juce::PopupMenu::Options().withTargetComponent (ed != nullptr ? ed : this).withTargetScreenArea (screenArea);
    }

    // disquette : enregistrer / exporter / importer
    void presetFileMenu()
    {
        juce::PopupMenu m;
        useAccent();
        MenuStyle::header (m, MenuStyle::icoSave, col::accent, "Presets", proc.getPresetName());
        addPresetFileItems (m);
        juce::Component::SafePointer<ImpulseContent> sp (this);
        MenuStyle::styled (m, menuLookFor (this)).showMenuAsync (menuOptions (save.getScreenBounds()),
                         [sp] (int r) { if (sp != nullptr) sp->handlePresetChoice (r, {}); });
    }

    void exportBlend()
    {
        const auto a = proc.getInfo (0), b = proc.getInfo (1);
        juce::String nm;
        if (a.loaded) nm << juce::File::createFileWithoutCheckingPath (a.name).getFileNameWithoutExtension();
        if (a.loaded && b.loaded) nm << " + ";
        if (b.loaded) nm << juce::File::createFileWithoutCheckingPath (b.name).getFileNameWithoutExtension();
        const auto folder = proc.startFolder (a.loaded ? 0 : 1);
        chooser = std::make_unique<juce::FileChooser> ("Export blended IR", folder.getChildFile (juce::File::createLegalFileName (nm + " (blend).wav")), "*.wav");
        juce::Component::SafePointer<ImpulseContent> sp (this);
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                              [sp] (const juce::FileChooser& fc)
                              {
                                  if (sp == nullptr) return;
                                  auto f = fc.getResult();
                                  if (f == juce::File()) return;
                                  if (! f.hasFileExtension ("wav")) f = f.withFileExtension ("wav");
                                  juce::String err;
                                  if (sp->proc.exportBlend (f, err)) sp->showStatus ("IR EXPORTED   " + f.getFileName());
                                  else sp->showStatus (err);
                              });
    }

    void exportPreset()
    {
        const auto name = proc.getPresetName().isNotEmpty() ? proc.getPresetName() : juce::String ("Impulse preset");
        chooser = std::make_unique<juce::FileChooser> ("Export Impulse preset",
                      juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (juce::File::createLegalFileName (name) + ".impulse"),
                      "*.impulse");
        juce::Component::SafePointer<ImpulseContent> sp (this);
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                | juce::FileBrowserComponent::warnAboutOverwriting,
                              [sp] (const juce::FileChooser& fc)
                              {
                                  if (sp == nullptr) return;
                                  auto f = fc.getResult();
                                  if (f == juce::File()) return;
                                  f = NineHandsSettings::withExtension (f, "impulse");
                                  sp->showStatus (sp->proc.exportPreset (f) ? "Preset exported: " + f.getFileName() : juce::String ("Export failed"));
                              });
    }

    void importPreset()
    {
        chooser = std::make_unique<juce::FileChooser> ("Import Impulse preset",
                      juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.impulse");
        juce::Component::SafePointer<ImpulseContent> sp (this);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [sp] (const juce::FileChooser& fc)
                              {
                                  if (sp == nullptr) return;
                                  const auto f = fc.getResult();
                                  if (! f.existsAsFile()) return;
                                  sp->showStatus (sp->proc.importPreset (f) ? "Preset imported: " + sp->proc.getPresetName() : juce::String ("Not an Impulse preset"));
                                  sp->repaint();
                              });
    }

    void askPresetName()
    {
        auto* aw = new juce::AlertWindow ("Save Preset", "Preset name (IRs are saved inside the preset):", juce::MessageBoxIconType::NoIcon);
        aw->addTextEditor ("name", proc.getPresetName().isNotEmpty() ? proc.getPresetName() : juce::String ("My preset"));
        if (auto* te = aw->getTextEditor ("name")) te->setLookAndFeel (menuLookFor (this));   // clic droit : menu standard du plugin
        aw->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
        aw->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::Component::SafePointer<ImpulseContent> sp (this);
        aw->enterModalState (true, juce::ModalCallbackFunction::create ([sp, aw] (int r)
        {
            if (r == 1 && sp != nullptr)
            {
                sp->proc.savePreset (aw->getTextEditorContents ("name"));
                sp->showStatus ("Preset saved: " + sp->proc.getPresetName());
            }
        }), true);
    }

    // ---------------------------------------------------------------- etat / timer
public:
    bool polarityShown = false;
    std::vector<float> respA, respB, respMix;     // reponses en frequence affichees
    juce::String respKey;
    void showStatus (const juce::String& s) { statusMsg = s; statusUntil = juce::Time::getMillisecondCounter() + 1500; askRepaint (toInt (rStatus)); }
private:
    juce::String statusText() const
    {
        const int lt = proc.learnTarget.load();
        if (lt >= 0) return juce::String ("MIDI LEARN: move a control for ") + ImpulseProcessor::learnDef (lt).name;
        const auto now = juce::Time::getMillisecondCounter();
        if (learnMsg.isNotEmpty() && now < learnMsgUntil) return learnMsg;
        if (statusMsg.isNotEmpty() && now < statusUntil) return statusMsg;
        return {};
    }

    void refreshInfos()
    {
        for (int s = 0; s < 2; ++s)
        {
            const auto old = info[s].error;
            info[s] = proc.getInfo (s);
            if (info[s].error.isNotEmpty() && info[s].error != old) errUntil[s] = juce::Time::getMillisecondCounter() + 4000;
        }
        drawnInfoVersion = proc.getInfoVersion();
    }

    void askRepaint (juce::Rectangle<int> r)
    {
        repaint (r);
        if (repaintAskedMs == 0) repaintAskedMs = juce::Time::getMillisecondCounter();
    }

    void updateBackgroundCache (ImpulseEditor& ed, juce::uint32 now)
    {
        if (now - lastScaleCheck >= 250)
        {
            lastScaleCheck = now;
            const float sc = juce::Component::getApproximateScaleFactorForComponent (&ed);
            if (std::abs (sc - displayScale) > 0.001f) { displayScale = sc; resizeSettle = juce::jmax (resizeSettle, 1); }
        }
        if (resizeSettle > 0 && --resizeSettle == 0)
        {
            const float px = (float) ed.getWidth() / kVisW * displayScale;
            const int tw = juce::jlimit (64, kW * 4, (int) std::lround (kW * px));
            const int th = juce::jlimit (32, kH * 4, (int) std::lround (kH * px));
            if (! bgCache.isValid() || bgCache.getWidth() != tw || bgCache.getHeight() != th)
            {
                juce::Image img (juce::Image::RGB, tw, th, true);
                {
                    juce::Graphics g (img);
                    g.addTransform (juce::AffineTransform::scale ((float) tw / (float) kW, (float) th / (float) kH));
                    drawStatic (g);
                }
                bgCache = img;
                askRepaint (getLocalBounds());
            }
        }
    }

    void timerCallback() override
    {
        const auto now = juce::Time::getMillisecondCounter();
        if (auto* ed = findParentComponentOfClass<ImpulseEditor>())
        {
            ed->checkRenderer();
            updateBackgroundCache (*ed, now);
            if (repaintAskedMs != 0 && now - repaintAskedMs > 1500 && isShowing())
            {
                repaintAskedMs = 0;
                ed->resetRenderer();
                repaint();
            }
        }

        if (proc.getInfoVersion() != drawnInfoVersion)
        {
            refreshInfos();
            for (int s = 0; s < 2; ++s) { askRepaint (toInt (rCard[s])); askRepaint (toInt (rWave[s])); askRepaint (toInt (rName.translated (s * kCardDx, 0))); }   // le nom est au-dessus de la carte (v005)
            askRepaint (toInt (rPreset));
        }
        // reponse en frequence : recalculee quand un reglage qui la change bouge
        if (proc.freqView.load())
        {
            juce::String key;
            for (auto* id : { "mix", "gainA", "gainB", "muteA", "muteB", "phaseA", "phaseB", "variphi", "lowcut", "highcut" })
                key << juce::String (proc.apvts.getRawParameterValue (id)->load(), 3) << ';';
            key << (int) proc.getInfoVersion() << ';' << proc.getCutSlope();
            if (key != respKey)
            {
                respKey = key;
                proc.getResponses (respA, respB, respMix);
                // lissage au 1/6 d'octave (en puissance) : courbe lisible, comme les analyseurs de studio
                for (auto* v : { &respA, &respB, &respMix })
                {
                    if (v->empty()) continue;
                    std::vector<float> t (v->size());
                    for (int i = 0; i < (int) v->size(); ++i)
                    {
                        double e = 0, w = 0;
                        for (int k = -2; k <= 2; ++k)
                        {
                            const int j = juce::jlimit (0, (int) v->size() - 1, i + k);
                            const double wk = k == 0 ? 1.0 : (std::abs (k) == 1 ? 0.75 : 0.35);
                            e += wk * std::pow (10.0, (*v)[(size_t) j] / 10.0); w += wk;
                        }
                        t[(size_t) i] = (float) (10.0 * std::log10 (e / w + 1e-24));
                    }
                    *v = std::move (t);
                }
                for (int s = 0; s < 2; ++s) askRepaint (toInt (rWave[s]));
            }
        }
        // A et B en opposition de polarite (ils s'annulent) : prevenir une fois
        {
            const bool opp = proc.polarityOpposed();
            if (opp && ! polarityShown) { statusMsg = juce::CharPointer_UTF8 ("A / B OUT OF POLARITY   PRESS \xc3\x98 ON B"); statusUntil = now + 4000; askRepaint (toInt (rStatus)); }
            polarityShown = opp;
        }
        for (int s = 0; s < 2; ++s)
            if (errUntil[s] != 0 && now > errUntil[s]) { errUntil[s] = 0; askRepaint (toInt (rName.translated (s * kCardDx, 0))); }

        // nom du preset (modifie / charge)
        const auto pv = proc.getPresetVersion();
        const auto pn = proc.getPresetName() + (proc.isPresetDirty() ? "*" : "");
        if (pv != drawnPresetVersion || pn != drawnPresetName) { drawnPresetVersion = pv; drawnPresetName = pn; askRepaint (toInt (rPreset)); }

        // MIDI Learn : confirmation 2 s, clignotement de la commande en attente
        const int learned = proc.lastLearned.exchange (-1);
        if (learned >= 0)
        {
            learnMsg = juce::String (ImpulseProcessor::learnDef (learned).name) + " = " + proc.learnAssignText (learned);
            learnMsgUntil = now + 2000;
        }
        const int lt = proc.learnTarget.load();
        const bool blink = lt >= 0 && (now / 250) % 2 == 0;
        if (lt != drawnLearn || blink != drawnBlink)
        {
            for (auto* c : getChildren()) if (c != &library) c->repaint();
            drawnLearn = lt; drawnBlink = blink;
        }

        const auto st = statusText();
        if (st != drawnStatus) { drawnStatus = st; askRepaint (toInt (rStatus.expanded (4))); }
    }

    ImpulseProcessor& proc;
    LibHost libHost;
    LibraryPanel library;
    ToggleBtn power;
    Knob mix, over, vari;
    IconBtn save, gear;
    SlotUI slot[2];
    std::unique_ptr<juce::FileChooser> chooser;
    IRInfo info[2];
    juce::uint32 errUntil[2] {};
    juce::uint32 drawnInfoVersion = 0, drawnPresetVersion = 0;
    juce::String drawnPresetName, drawnStatus, statusMsg, learnMsg;
    juce::uint32 statusUntil = 0, learnMsgUntil = 0;
    int drawnLearn = -1, dropHover = -1;
    bool drawnBlink = false;
    // logos vectoriels (SVG fournis) : nets a toutes les tailles

    // anti-gel v2
    juce::Image bgCache;
    juce::Image bgScaled; int bgScaledFor = 0;
    int resizeSettle = 2;
    float displayScale = 1.0f;
    juce::uint32 lastScaleCheck = 0, lastPaintMs = 0, repaintAskedMs = 0;
};

// ============================================================================ editeur
ImpulseEditor::ImpulseEditor (ImpulseProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    MenuStyle::TextField::lookFor = [] (juce::Component* c) { return menuLookFor (c); };   // clic droit des champs de texte = menu standard
    setOpaque (true);
    menuLook = std::make_unique<MenuStyle::MenuLnf>();
    setLookAndFeel (menuLook.get());               // menus clic droit au design d'Octopus (les menus visent l'editeur)
    content = std::make_unique<ImpulseContent> (proc);
    addAndMakeVisible (*content);
    setResizable (true, true);
    // jamais plus petit que la taille par defaut (« 60 % »)
    setResizeLimits (kWin, kWinH, (int) std::lround (kWin * 2.5f), (int) std::lround (kWinH * 2.5f));   // jusqu'a 150 %
    hostLock.setLimits (kWin, kWinH, (int) std::lround (kWin * 2.5f), (int) std::lround (kWinH * 2.5f));
    getConstrainer()->setFixedAspectRatio ((double) kVisW / (double) kVisH);
    applyScaleIndex (NineHandsWindow::openIndex (JucePlugin_Name, proc.uiScaleIdx.load(), numSizes));
}

ImpulseEditor::~ImpulseEditor()
{
    juce::PopupMenu::dismissAllActiveMenus();
    content.reset();
    setLookAndFeel (nullptr);
}

// Anti-gel (Windows) : moteur de rendu logiciel au lieu de Direct2D
void ImpulseEditor::useSoftwareRenderer()
{
    auto* peer = getPeer();
    if (peer == nullptr) return;
   #if JUCE_WINDOWS
    int sw = peer->getAvailableRenderingEngines().indexOf ("Software Renderer");
    if (sw < 0) sw = 0;
    if (peer->getCurrentRenderingEngine() != sw)
        peer->setCurrentRenderingEngine (sw);
   #endif
    if ((void*) peer != lastPeer) { lastPeer = (void*) peer; repaint(); }
    lastRendererCheck = juce::Time::getMillisecondCounter();
}

void ImpulseEditor::checkRenderer()
{
    if ((void*) getPeer() != lastPeer || juce::Time::getMillisecondCounter() - lastRendererCheck >= 1000)
        useSoftwareRenderer();
    if (stacked) return;                          // vue collee sous Ampire : sa taille vient d'Ampire
    hostLock.track (*this);
    sizeKeeper.tick (*this, getWidth(), [this] { return scaleWidth (NineHandsWindow::openIndex (JucePlugin_Name, proc.uiScaleIdx.load(), numSizes)); },
                     [this] (int) { applyScaleIndex (NineHandsWindow::openIndex (JucePlugin_Name, proc.uiScaleIdx.load(), numSizes)); });
}

void ImpulseEditor::resetRenderer()
{
    lastPeer = nullptr;
    useSoftwareRenderer();
    repaint();
}

void ImpulseEditor::paint (juce::Graphics& g) { g.fillAll (col::outer); }

// dossier des IR par defaut : le bouton dossier s'ouvre la quand le slot est vide,
// et les fleches d'un slot vide parcourent ce dossier
void ImpulseEditor::chooseIRFolder()
{
    const auto cur = ImpulseSettings::irFolder (JucePlugin_Name);
    folderChooser = std::make_unique<juce::FileChooser> ("Default IR folder", cur.isDirectory() ? cur : proc.lastFolder);
    juce::Component::SafePointer<ImpulseEditor> sp (this);
    folderChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                                [sp] (const juce::FileChooser& fc)
                                {
                                    const auto f = fc.getResult();
                                    if (f.isDirectory())
                                    {
                                        ImpulseSettings::setIrFolder (JucePlugin_Name, f);
                                        if (sp != nullptr) { sp->content->setLibraryRoot (f); sp->content->showStatus ("IR folder: " + f.getFileName()); }
                                    }
                                });
}

void ImpulseEditor::openLibrary (int slot) { content->openLibrary (slot); }
#if IMPULSE_TOOL
void ImpulseEditor::previewLibrary (int tab, bool signedIn) { content->previewLibrary (tab, signedIn); }
#endif

// nuancier d'Octopus, ouvert dans la fenetre du plugin pres de 'near' (pas de fenetre flottante que l'hote pourrait cacher)
void ImpulseEditor::openColourPicker (juce::Component* near)
{
    const float s = (float) getWidth() / (float) kWin;
    auto picker = std::make_unique<WigaColourPicker> ("Impulse colour", juce::Colour (proc.accentColour.load()),
                                                      juce::jlimit (0.85f, 1.6f, s), JucePlugin_Name);
    juce::Component::SafePointer<ImpulseEditor> sp (this);
    auto apply = [sp] (juce::Colour c)
    {
        if (sp == nullptr) return;
        sp->proc.accentColour = c.getARGB();                          // en direct, sans acces disque
        sp->content->repaint();
    };
    picker->onChange = apply;
    picker->onCommit = [] (juce::Colour c) { ImpulseSettings::setAccent (JucePlugin_Name, c.getARGB()); };   // couleur des nouvelles fenetres
    picker->onDefault = [apply] { apply (juce::Colour (ImpulseSettings::kDefaultAccent)); };
    auto area = near != nullptr ? getLocalArea (near, near->getLocalBounds()) : getLocalBounds().withSizeKeepingCentre (10, 10);
    auto* layer = new WigaPickerLayer (std::move (picker), area, getLocalBounds());   // se detruit en se fermant
    addAndMakeVisible (layer);
    layer->toFront (true);
}
void ImpulseEditor::parentHierarchyChanged() { useSoftwareRenderer(); if (! stacked) hostLock.track (*this); }
void ImpulseEditor::visibilityChanged() { useSoftwareRenderer(); if (isShowing()) repaint(); }

void ImpulseEditor::resized()
{
    const float s = (float) getWidth() / kVisW;
    content->setTransform (juce::AffineTransform::translation (-kVisX, -kVisY).scaled (s));
    content->setBounds (0, 0, kW, kH);
    content->editorResized();            // jamais de setSize ici (boucle avec l'hote a 125 / 150 %)
}

int ImpulseEditor::getScaleIndex() const
{
    const float s = (float) getWidth() / (float) kWin;
    for (int i = 0; i < numSizes; ++i) if (std::abs (s - kScales[i]) < 0.02f) return i;
    return -1;
}

void ImpulseEditor::setScaleIndex (int idx)
{
    idx = juce::jlimit (-1, numSizes - 1, idx);
    proc.uiScaleIdx = idx;
    applyScaleIndex (idx < 0 ? WigaWindowSize::defaultIndex (JucePlugin_Name, numSizes) : idx);
}

int ImpulseEditor::scaleWidth (int idx) { return (int) std::lround (kWin * kScales[juce::jlimit (0, numSizes - 1, idx)]); }

void ImpulseEditor::applyScaleIndex (int idx)
{
    const int w = scaleWidth (idx);
    setSize (w, (int) std::lround ((double) w * kVisH / kVisW));
    if (! stacked) hostLock.enforce();
}

// ============================================================================ menus clic droit
static ImpulseProcessor* procFor (juce::Component* c)
{
    if (c == nullptr) return nullptr;
    if (auto* ed = dynamic_cast<ImpulseEditor*> (c)) return &ed->getProc();
    if (auto* ed = c->findParentComponentOfClass<ImpulseEditor>()) return &ed->getProc();
    return nullptr;
}

// Plugin size : ids 101..103 = tailles de cette fenetre, 120 + i = taille des nouvelles fenetres
static void addSizeItems (juce::PopupMenu& m, juce::Component& c)
{
    auto* ed = c.findParentComponentOfClass<ImpulseEditor>();
    if (ed == nullptr) ed = dynamic_cast<ImpulseEditor*> (&c);
    const int cur = ed != nullptr ? ed->getScaleIndex() : -1;
    const int def = WigaWindowSize::defaultIndex (JucePlugin_Name, ImpulseEditor::numSizes);
    const char* names[ImpulseEditor::numSizes] = { "60 %", "75 %", "100 %" };
    juce::PopupMenu defSizes;
    for (int i = 0; i < ImpulseEditor::numSizes; ++i)
    {
        m.addItem (NineHandsWindow::idSize + i, juce::String (names[i]) + (i == def ? "  (Default)" : ""), true, cur == i);
        defSizes.addItem (NineHandsWindow::idDefault + i, names[i], true, i == def);
    }
    m.addSeparator();
    m.addSubMenu ("Default Size", defSizes);
}

static bool handleSizeChoice (int r, juce::Component* c)
{
    if (c == nullptr) return false;
    auto* ed = c->findParentComponentOfClass<ImpulseEditor>();
    if (ed == nullptr) ed = dynamic_cast<ImpulseEditor*> (c);
    if (ed == nullptr) return false;
    int inst = ed->getProc().uiScaleIdx.load();
    if (NineHandsWindow::handleSize (r, JucePlugin_Name, ImpulseEditor::numSizes, inst) < 0) return false;
    ed->setScaleIndex (inst);                  // -1 = suit la taille par defaut (ne fige pas l'instance)
    return true;
}

static juce::String assignText (ImpulseProcessor& p, int i)
{
    const auto t = p.learnAssignText (i);
    return t == "none" ? juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x94")) : t;
}

static bool handleLearnChoice (int r, ImpulseProcessor* p)
{
    if (r < 1000 || r > 1299 || p == nullptr) return false;
    if (r < 1000 + ImpulseProcessor::numLearn) p->learnTarget.store (p->learnTarget.load() == r - 1000 ? -1 : r - 1000);
    else if (r >= 1100 && r < 1100 + ImpulseProcessor::numLearn) p->clearLearn (r - 1100);
    else if (r == 1200) p->learnTarget.store (-1);
    else if (r == 1201) p->resetMidiMap();
    else if (r == 1202) p->toggleMomentary = true;
    else if (r == 1203) p->toggleMomentary = false;
    return true;
}

// clic droit sur une commande (ou ailleurs) et roue dentee : le meme menu partout
static void showContextMenu (juce::Component& c, int learnIdx)
{
    auto* content = dynamic_cast<ImpulseContent*> (&c);
    if (content == nullptr) content = c.findParentComponentOfClass<ImpulseContent>();
    if (content != nullptr) content->showMainMenu (&c, learnIdx, -1);
}

juce::PopupMenu ImpulseEditor::buildContextMenu (int learnIdx)
{
    juce::StringArray names; juce::String path;
    return content->buildMenu (learnIdx, -1, names, path);
}

static void showGearMenu (juce::Component& c)
{
    auto* content = c.findParentComponentOfClass<ImpulseContent>();
    if (content != nullptr) content->showMainMenu (&c, -1, -1, false);
}
