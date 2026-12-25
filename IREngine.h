#pragma once
// ============================================================================
// Impulse : preparation des IR (thread de messages, jamais le thread audio)
//  - re-echantillonnage sinc fenetre (Kaiser) avec table precalculee (rapide meme pour une reverb de 10 s)
//  - retard fractionnaire (alignement a une fraction d'echantillon pres)
//  - transformation en phase minimale (methode du cepstre)
//  - longueur limitee avec fondu de fin
//  - alignement automatique de B sur A (correlation croisee, sous-echantillon)
// ============================================================================
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <vector>

namespace ir
{
    // ---------------------------------------------------------------- noyau sinc fenetre (Kaiser), en table
    struct SincTable
    {
        static constexpr int zeros = 24;           // passages par zero de chaque cote
        static constexpr int perZero = 512;        // points de table par passage par zero
        std::vector<float> win;                    // fenetre de Kaiser sur [0, 1] (u = |x| / demi-largeur)

        SincTable()
        {
            constexpr double beta = 8.0;
            const double i0b = besselI0 (beta);
            const int n = zeros * perZero;
            win.resize ((size_t) n + 2);
            for (int i = 0; i <= n + 1; ++i)
            {
                const double u = juce::jmin (1.0, (double) i / n);
                win[(size_t) i] = (float) (besselI0 (beta * std::sqrt (juce::jmax (0.0, 1.0 - u * u))) / i0b);
            }
        }
        static const SincTable& get() { static SincTable t; return t; }

        // fenetre a u in [0, 1)
        inline double window (double u) const
        {
            const double p = u * (double) (zeros * perZero);
            const int i = (int) p;
            const double f = p - i;
            return win[(size_t) i] + f * (win[(size_t) i + 1] - win[(size_t) i]);
        }
        static double besselI0 (double x)
        {
            double sum = 1.0, term = 1.0;
            const double q = x * x * 0.25;
            for (int k = 1; k < 60; ++k) { term *= q / ((double) k * k); sum += term; if (term < 1e-14 * sum) break; }
            return sum;
        }
    };

    // re-echantillonnage + retard de sortie (en echantillons de sortie, >= 0)
    // out[n] = in(t) avec t = (n - delayOut) * srcRate / dstRate ; la reponse en frequence est conservee
    inline juce::AudioBuffer<float> resample (const juce::AudioBuffer<float>& in, double srcRate, double dstRate, double delayOut = 0.0)
    {
        const bool sameRate = srcRate <= 0 || dstRate <= 0 || std::abs (srcRate - dstRate) < 0.5;
        const double r = sameRate ? 1.0 : srcRate / dstRate;
        const int nIn = in.getNumSamples(), nCh = in.getNumChannels();
        if (sameRate && std::abs (delayOut) < 1.0e-6) return in;
        const int whole = (int) std::floor (delayOut);
        const double frac = delayOut - whole;
        if (sameRate && frac < 1.0e-6)
        {
            // retard entier seulement : decalage exact, sans filtre
            juce::AudioBuffer<float> out (nCh, nIn + whole);
            out.clear();
            for (int c = 0; c < nCh; ++c) out.copyFrom (c, whole, in, c, 0, nIn);
            return out;
        }
        const auto& T = SincTable::get();
        const double cutoff = juce::jmin (1.0, 1.0 / r) * (sameRate ? 1.0 : 0.97);   // anti-repliement
        const double halfW = SincTable::zeros / cutoff;
        const int nOut = juce::jmax (1, (int) std::ceil (nIn / r + delayOut) + 1);
        juce::AudioBuffer<float> out (nCh, nOut);
        // noyau complet (sinc x fenetre) en table, 1024 points par echantillon d'entree, interpolation lineaire
        constexpr int res = 1024;
        const int tn = (int) std::ceil (halfW * res) + 2;
        std::vector<double> h ((size_t) tn);
        const double pi = juce::MathConstants<double>::pi;
        for (int i = 0; i < tn; ++i)
        {
            const double x = (double) i / res, u = x / halfW;
            if (u >= 1.0) { h[(size_t) i] = 0.0; continue; }
            const double bx = cutoff * x;
            const double sinc = bx < 1e-9 ? 1.0 : std::sin (pi * bx) / (pi * bx);
            h[(size_t) i] = cutoff * sinc * T.window (u);
        }
        std::vector<double> w;
        w.reserve ((size_t) (2 * halfW + 4));
        for (int n = 0; n < nOut; ++n)
        {
            const double t = (n - delayOut) * r;
            const int k0 = juce::jmax (0, (int) std::ceil (t - halfW)), k1 = juce::jmin (nIn - 1, (int) std::floor (t + halfW));
            if (k1 < k0) { for (int c = 0; c < nCh; ++c) out.setSample (c, n, 0.0f); continue; }
            w.clear();
            for (int k = k0; k <= k1; ++k)
            {
                const double p = std::abs (t - k) * res;
                const int i = (int) p;
                if (i >= tn - 1) { w.push_back (0.0); continue; }
                const double f = p - i;
                w.push_back (h[(size_t) i] + f * (h[(size_t) i + 1] - h[(size_t) i]));
            }
            for (int c = 0; c < nCh; ++c)
            {
                const float* src = in.getReadPointer (c);
                double acc = 0.0;
                for (int k = k0, j = 0; k <= k1; ++k, ++j) acc += w[(size_t) j] * src[k];
                out.setSample (c, n, (float) (acc * r));
            }
        }
        return out;
    }

    // ---------------------------------------------------------------- phase minimale (cepstre)
    inline juce::AudioBuffer<float> minimumPhase (const juce::AudioBuffer<float>& in)
    {
        const int len = in.getNumSamples();
        if (len < 8) return in;
        int order = 1;
        while ((1 << order) < len * 4 && order < 22) ++order;
        const int N = 1 << order;
        juce::dsp::FFT fft (order);
        juce::AudioBuffer<float> out (in.getNumChannels(), len);
        std::vector<std::complex<float>> a ((size_t) N), b ((size_t) N);
        for (int c = 0; c < in.getNumChannels(); ++c)
        {
            const float* x = in.getReadPointer (c);
            for (int i = 0; i < N; ++i) a[(size_t) i] = { i < len ? x[i] : 0.0f, 0.0f };
            fft.perform (a.data(), b.data(), false);                          // spectre
            float peak = 0.0f;
            for (auto& v : b) peak = juce::jmax (peak, std::abs (v));
            const float floor = juce::jmax (1.0e-12f, peak * 1.0e-6f);       // -120 dB sous la crete
            for (int i = 0; i < N; ++i) a[(size_t) i] = { std::log (juce::jmax (floor, std::abs (b[(size_t) i]))), 0.0f };
            fft.perform (a.data(), b.data(), true);                           // cepstre reel (JUCE divise par N)
            // repliement : c0, 2 c1..c(N/2-1), c(N/2), 0 ailleurs
            for (int i = 0; i < N; ++i)
            {
                float v = b[(size_t) i].real();
                if (i == 0 || i == N / 2) {}
                else if (i < N / 2) v *= 2.0f;
                else v = 0.0f;
                a[(size_t) i] = { v, 0.0f };
            }
            fft.perform (a.data(), b.data(), false);
            for (int i = 0; i < N; ++i) a[(size_t) i] = std::exp (b[(size_t) i]);
            fft.perform (a.data(), b.data(), true);
            float* y = out.getWritePointer (c);
            for (int i = 0; i < len; ++i) y[i] = b[(size_t) i].real();
        }
        return out;
    }

    // ---------------------------------------------------------------- longueur limitee, fondu de fin
    inline void limitLength (juce::AudioBuffer<float>& buf, double rate, double maxMs)
    {
        if (maxMs <= 0.0 || rate <= 0.0) return;
        const int keep = juce::jmax (16, (int) std::lround (maxMs * 0.001 * rate));
        if (keep >= buf.getNumSamples()) return;
        const int fade = juce::jmax (8, juce::jmin (keep / 5, (int) (0.010 * rate)));   // 20 % de la longueur, 10 ms au plus
        juce::AudioBuffer<float> t (buf.getNumChannels(), keep);
        for (int c = 0; c < buf.getNumChannels(); ++c)
        {
            t.copyFrom (c, 0, buf, c, 0, keep);
            float* d = t.getWritePointer (c);
            for (int i = 0; i < fade; ++i)
                d[keep - fade + i] *= 0.5f * (1.0f + std::cos (juce::MathConstants<float>::pi * (float) (i + 1) / (float) fade));
        }
        buf = std::move (t);
    }

    // ---------------------------------------------------------------- alignement de B sur A
    // renvoie le retard de B par rapport a A (echantillons, fractionnaire) au pic de correlation des deux IR (en valeur
    // absolue : le calage ne depend pas de la polarite) : > 0 = B arrive apres A ; recherche dans +/- maxLag.
    // quality : correlation normalisee au pic, signee (< 0 : B est en opposition de polarite avec A)
    inline double findLag (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, int maxLag, float* quality = nullptr)
    {
        const int win = juce::jmin (juce::jmin (a.getNumSamples(), b.getNumSamples()) + maxLag, 4096);
        auto mono = [win] (const juce::AudioBuffer<float>& x)
        {
            std::vector<double> m ((size_t) win, 0.0);
            for (int c = 0; c < x.getNumChannels(); ++c)
                for (int i = 0; i < juce::jmin (win, x.getNumSamples()); ++i) m[(size_t) i] += x.getSample (c, i) / x.getNumChannels();
            return m;
        };
        const auto ma = mono (a), mb = mono (b);
        double ea = 0, eb = 0;
        for (int i = 0; i < win; ++i) { ea += ma[(size_t) i] * ma[(size_t) i]; eb += mb[(size_t) i] * mb[(size_t) i]; }
        if (ea <= 0 || eb <= 0) { if (quality) *quality = 0.0f; return 0.0; }
        std::vector<double> cc ((size_t) (2 * maxLag + 1));
        for (int L = -maxLag; L <= maxLag; ++L)
        {
            double s = 0.0;
            for (int i = 0; i < win; ++i) { const int j = i + L; if (j >= 0 && j < win) s += ma[(size_t) i] * mb[(size_t) j]; }
            cc[(size_t) (L + maxLag)] = s;
        }
        int best = maxLag;
        for (int i = 0; i < (int) cc.size(); ++i) if (std::abs (cc[(size_t) i]) > std::abs (cc[(size_t) best])) best = i;
        double lag = best - maxLag;
        if (best > 0 && best < (int) cc.size() - 1)
        {
            // pic parabolique : precision a une fraction d'echantillon
            const double sg = cc[(size_t) best] < 0 ? -1.0 : 1.0;
            const double y0 = sg * cc[(size_t) best - 1], y1 = sg * cc[(size_t) best], y2 = sg * cc[(size_t) best + 1];
            const double den = y0 - 2 * y1 + y2;
            if (std::abs (den) > 1e-20) lag += juce::jlimit (-0.5, 0.5, 0.5 * (y0 - y2) / den);
        }
        if (quality) *quality = (float) (cc[(size_t) best] / std::sqrt (ea * eb));
        return lag;
    }
}
