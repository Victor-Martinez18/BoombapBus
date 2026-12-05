#pragma once

#include <cmath>
#include <algorithm>
#include <array>

// ============================================================================
//  BusCompressor
//  Compresor estilo "bus de consola britanica de los 80" (VCA, feed-forward).
//  - Detector de pico con rodilla suave, balistica en el dominio de dB
//  - Release AUTO dependiente del programa (dos constantes de tiempo en paralelo)
//  - Range: limita la reduccion de ganancia maxima (suave)
//  - Filtro pasa-altos en el sidechain (SVF TPT 12 dB/oct)
//  - Stereo link variable
//  - Mix (compresion paralela) y Peak Clip (clipper suave a 0 dBFS)
//  Todo esto corre a la frecuencia sobremuestreada.
// ============================================================================
class BusCompressor
{
public:
    static constexpr int maxChannels = 2;

    struct Settings
    {
        float thresholdDb = -10.0f;
        float ratio       = 4.0f;
        float attackMs    = 10.0f;
        float releaseS    = 0.4f;   // <= 0 significa AUTO
        float makeupDb    = 0.0f;
        float rangeDb     = 40.0f;  // >= 40 significa sin limite ("Full")
        float scHpfHz     = 20.0f;  // <= 20 significa apagado
        float link        = 1.0f;   // 0..1
        float mix         = 1.0f;   // 0..1
        bool  compIn      = true;
        bool  peakClip    = false;
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        reset();
    }

    void reset()
    {
        for (auto& c : ch)
            c = ChannelState{};
        currentMakeup = -1.0f;
        currentMix    = -1.0f;
    }

    void setSettings (const Settings& s) { settings = s; }

    // main: canales a procesar (in-place). sc: canales del detector (pueden ser los mismos).
    // grOut: reduccion de ganancia maxima de este bloque por canal (dB, positivo).
    void process (float* const* main, int numMain,
                  const float* const* sc, int numSc,
                  int numSamples, float* grOut)
    {
        numMain = std::min (numMain, maxChannels);
        numSc   = std::max (1, std::min (numSc, maxChannels));

        const auto& s = settings;

        // --- coeficientes ---------------------------------------------------
        const float aAtt  = coeff (s.attackMs * 0.001f);
        const bool  autoR = s.releaseS <= 0.0f;
        const float aRel  = coeff (autoR ? 0.1f : s.releaseS);
        const float aSlowAtt = coeff (std::max (0.15f, s.attackMs * 0.03f));
        const float aSlowRel = coeff (1.5f);

        const float slope   = 1.0f - 1.0f / std::max (1.0f, s.ratio);
        const float knee    = 4.0f;
        const float rangeDb = s.rangeDb >= 39.99f ? 0.0f : std::max (0.5f, s.rangeDb);

        const bool hpfOn = s.scHpfHz > 20.5f;
        float g = 0, k = 0, a1 = 0, a2 = 0, a3 = 0;
        if (hpfOn)
        {
            const float fc = std::min (s.scHpfHz, (float) (fs * 0.45));
            g  = std::tan (pi * fc / (float) fs);
            k  = 1.41421356f;               // Q = 0.707
            a1 = 1.0f / (1.0f + g * (g + k));
            a2 = g * a1;
            a3 = g * a2;
        }

        // Rampas lineales para makeup y mix (evita clics)
        const float targetMakeup = s.compIn ? dbToGain (s.makeupDb) : 1.0f;
        const float targetMix    = s.compIn ? s.mix : 0.0f;
        if (currentMakeup < 0.0f) currentMakeup = targetMakeup;
        if (currentMix    < 0.0f) currentMix    = targetMix;
        const float dMakeup = (targetMakeup - currentMakeup) / (float) numSamples;
        const float dMix    = (targetMix    - currentMix)    / (float) numSamples;

        float grMax[maxChannels] = { 0.0f, 0.0f };

        for (int n = 0; n < numSamples; ++n)
        {
            float env[maxChannels] = { 0.0f, 0.0f };

            // --- detector por canal -----------------------------------------
            for (int c = 0; c < numMain; ++c)
            {
                auto& st = ch[(size_t) c];
                float x = sc[std::min (c, numSc - 1)][n];

                if (hpfOn)
                {
                    const float v3 = x - st.ic2;
                    const float v1 = a1 * st.ic1 + a2 * v3;
                    const float v2 = st.ic2 + a2 * st.ic1 + a3 * v3;
                    st.ic1 = 2.0f * v1 - st.ic1;
                    st.ic2 = 2.0f * v2 - st.ic2;
                    x = x - k * v1 - v2;    // salida pasa-altos
                }

                const float levelDb = gainToDb (std::abs (x));
                float target = gainComputer (levelDb, s.thresholdDb, slope, knee);
                if (rangeDb > 0.0f)
                    target = rangeDb * std::tanh (target / rangeDb);

                // balistica (dominio dB, positivo = reduccion)
                st.fast = target > st.fast ? aAtt * st.fast + (1.0f - aAtt) * target
                                           : aRel * st.fast + (1.0f - aRel) * target;
                if (autoR)
                {
                    st.slow = target > st.slow ? aSlowAtt * st.slow + (1.0f - aSlowAtt) * target
                                               : aSlowRel * st.slow + (1.0f - aSlowRel) * target;
                    env[c] = std::max (st.fast, st.slow);
                }
                else
                {
                    env[c] = st.fast;
                }
            }

            // --- stereo link ------------------------------------------------
            if (numMain == 2)
            {
                const float linked = std::max (env[0], env[1]);
                env[0] += s.link * (linked - env[0]);
                env[1] += s.link * (linked - env[1]);
            }

            currentMakeup += dMakeup;
            currentMix    += dMix;

            // --- VCA + mix + clip -------------------------------------------
            for (int c = 0; c < numMain; ++c)
            {
                const float gr  = s.compIn ? env[c] : 0.0f;
                grMax[c] = std::max (grMax[c], gr);

                const float dry = main[c][n];
                const float wet = dry * dbToGain (-gr) * currentMakeup;
                float y = dry + currentMix * (wet - dry);

                if (s.peakClip)
                    y = softClip (y);

                main[c][n] = y;
            }
        }

        currentMakeup = targetMakeup;
        currentMix    = targetMix;

        for (int c = 0; c < numMain; ++c)
            grOut[c] = grMax[c];
        if (numMain == 1)
            grOut[1] = grMax[0];
    }

    // Clipper suave: lineal hasta -4.4 dBFS, satura suavemente hasta un techo de 0 dBFS.
    static float softClip (float x) noexcept
    {
        constexpr float t = 0.6f;
        const float ax = std::abs (x);
        if (ax <= t) return x;
        const float y = t + (1.0f - t) * std::tanh ((ax - t) / (1.0f - t));
        return x < 0.0f ? -y : y;
    }

    static float gainComputer (float levelDb, float thrDb, float slope, float knee) noexcept
    {
        const float over = levelDb - thrDb;
        if (over <= -knee * 0.5f) return 0.0f;
        if (over >=  knee * 0.5f) return slope * over;
        const float t = over + knee * 0.5f;
        return slope * t * t / (2.0f * knee);
    }

private:
    struct ChannelState
    {
        float fast = 0.0f, slow = 0.0f;
        float ic1 = 0.0f, ic2 = 0.0f;
    };

    static constexpr float pi = 3.14159265358979f;

    float coeff (float seconds) const noexcept
    {
        return std::exp (-1.0f / (std::max (seconds, 1.0e-6f) * (float) fs));
    }

    static float gainToDb (float g) noexcept { return 20.0f * std::log10 (std::max (g, 1.0e-6f)); }
    static float dbToGain (float d) noexcept { return std::pow (10.0f, d * 0.05f); }

    double fs = 44100.0;
    Settings settings;
    std::array<ChannelState, maxChannels> ch {};
    float currentMakeup = -1.0f, currentMix = -1.0f;
};
