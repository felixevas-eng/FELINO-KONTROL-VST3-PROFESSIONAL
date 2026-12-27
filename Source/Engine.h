#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <vector>

namespace felino {

enum Id { clarity, nasal, carton, fr, sub, weight, air, gate, deess, comp, power,
          lowCut, highCut, input, output, phase, bypass, numParams };
using Values = std::array<float, numParams>;

// Limitador con anticipación y detección de picos entre muestras
struct TruePeak {
    static constexpr int N = 12, delay = 6;
    std::array<double, N> h{};
    std::array<std::array<double, N>, 3> fir{};
    double previous = 0;
    TruePeak() {
        const double pi = juce::MathConstants<double>::pi;
        for (int p = 0; p < 3; ++p) {
            double sum = 0;
            for (int i = 0; i < N; ++i) {
                const double t = i - 5 - (p + 1) * 0.25;
                fir[(size_t) p][(size_t) i] = std::sin(pi * t) / (pi * t) * (0.5 + 0.5 * std::cos(pi * t / 6.0));
                sum += fir[(size_t) p][(size_t) i];
            }
            for (auto& c : fir[(size_t) p]) c /= sum;
        }
    }
    void reset() { h.fill(0); previous = 0; }
    double push(double x) {
        std::move(h.begin() + 1, h.end(), h.begin());
        h[N - 1] = x;
        double inter = 0;
        for (auto& f : fir) {
            double y = 0;
            for (size_t i = 0; i < N; ++i) y += f[i] * h[i];
            inter = std::max(inter, std::abs(y));
        }
        const double result = std::max({std::abs(h[5]), inter, previous});
        previous = inter;
        return result;
    }
};

class Limiter {
public:
    void prepare(double sr) {
        L = std::max(8, (int) std::round(sr * 0.0015));
        rel = 1.0 - std::exp(-1.0 / (sr * 0.08));
        req.assign((size_t) L, 1.0); box.assign((size_t) L, 1.0);
        for (auto& d : line) d.assign((size_t) latency() + 1, 0.0);
        sum = L; env = 1; pos = wp = 0;
        for (auto& t : tp) t.reset();
    }
    int latency() const { return L - 1 + TruePeak::delay; }
    void process(double& l, double& r, double ceil) {
        const double peak = std::max(tp[0].push(l), tp[1].push(r));
        req[(size_t) pos] = peak > ceil ? ceil / peak : 1.0;
        double lowest = 1.0;                        // ventana corta: búsqueda directa
        if (req[(size_t) pos] < held) { held = req[(size_t) pos]; heldAge = 0; }
        else if (++heldAge >= L) {
            for (double v : req) lowest = std::min(lowest, v);
            held = lowest; heldAge = 0;
            for (int age = 0; age < L; ++age)
                if (req[(size_t) ((pos - age + L) % L)] <= lowest) { heldAge = age; break; }
        }
        env = std::min(held, env + (1.0 - env) * rel);
        sum += env - box[(size_t) pos]; box[(size_t) pos] = env; pos = (pos + 1) % L;
        const double g = std::min(1.0, sum / L);
        line[0][(size_t) wp] = l; line[1][(size_t) wp] = r;
        wp = (wp + 1) % (int) line[0].size();
        l = juce::jlimit(-ceil, ceil, line[0][(size_t) wp] * g);
        r = juce::jlimit(-ceil, ceil, line[1][(size_t) wp] * g);
    }
private:
    int L = 64, pos = 0, wp = 0, heldAge = 0;
    double rel = 0.001, env = 1, sum = 64, held = 1;
    std::vector<double> req, box, line[2];
    TruePeak tp[2];
};

// Filtro paramétrico RBJ (campana o estantería)
struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z[2][2] {};
    enum Type { peak, lowShelf, highShelf };
    void set(Type type, double sr, double f, double q, double db) {
        const double w = juce::MathConstants<double>::twoPi * std::min(f, sr * 0.45) / sr;
        const double A = std::pow(10.0, db / 40.0), c = std::cos(w), al = std::sin(w) / (2 * q);
        double n0, n1, n2, d0, d1, d2;
        if (type == peak) {
            n0 = 1 + al * A; n1 = -2 * c; n2 = 1 - al * A;
            d0 = 1 + al / A; d1 = -2 * c; d2 = 1 - al / A;
        } else {
            const double s = type == lowShelf ? 1.0 : -1.0, k = 2 * std::sqrt(A) * al;
            n0 = A * ((A + 1) - s * (A - 1) * c + k); n1 = s * 2 * A * ((A - 1) - s * (A + 1) * c);
            n2 = A * ((A + 1) - s * (A - 1) * c - k);
            d0 = (A + 1) + s * (A - 1) * c + k; d1 = -s * 2 * ((A - 1) + s * (A + 1) * c);
            d2 = (A + 1) + s * (A - 1) * c - k;
        }
        b0 = n0 / d0; b1 = n1 / d0; b2 = n2 / d0; a1 = d1 / d0; a2 = d2 / d0;
    }
    double run(int ch, double x) {
        const double y = b0 * x + z[ch][0];
        z[ch][0] = b1 * x - a1 * y + z[ch][1];
        z[ch][1] = b2 * x - a2 * y;
        return y;
    }
    void reset() { for (auto& c : z) c[0] = c[1] = 0; }
};

class Engine {
public:
    void prepare(double sr, const Values& v) {
        rate = sr; tick = 0;
        const juce::dsp::ProcessSpec spec{sr, 512, 2};
        using T = juce::dsp::StateVariableTPTFilterType;
        low.prepare(spec); low.setType(T::highpass);
        high.prepare(spec); high.setType(T::lowpass);
        split.prepare(spec); split.setCutoffFrequency(std::min(5500.0, sr * 0.4));
        detector.prepare({sr, 512, 2}); detector.setType(T::highpass);
        detector.setCutoffFrequency(std::min(5500.0, sr * 0.4));
        for (auto& b : eq) b.reset();
        limiter.prepare(sr);
        for (auto& d : dry) d.assign((size_t) limiter.latency() + 1, 0.0);
        dryPos = 0; gateEnv = sEnv = cEnv = 0; gateGain = 1; hold = 0;
        for (size_t i = 0; i < numParams; ++i) {
            smooth[i].reset(sr, 0.03); smooth[i].setCurrentAndTargetValue(v[i]); }
        now = v; update();
    }
    int latency() const { return limiter.latency(); }
    void set(const Values& v) { for (size_t i = 0; i < numParams; ++i) smooth[i].setTargetValue(v[i]); }

    template <typename F> void process(F* left, F* right, int count) {
        for (int k = 0; k < count; ++k) {
            for (size_t i = 0; i < numParams; ++i) now[i] = (float) smooth[i].getNextValue();
            if ((tick++ & 15) == 0) update();
            const double rawL = std::isfinite(left[k]) ? (double) left[k] : 0.0;
            const double rawR = right == nullptr ? rawL : (std::isfinite(right[k]) ? (double) right[k] : 0.0);
            double x[2] = {rawL * inGain, rawR * inGain};
            for (int ch = 0; ch < 2; ++ch) x[ch] = high.processSample(ch, low.processSample(ch, x[ch]));

            // puerta de ruido: histéresis de 4 dB y retención de 100 ms
            const double level = std::max(std::abs(x[0]), std::abs(x[1]));
            gateEnv = std::max(level, gateEnv * gateDecay);
            if (gateEnv > openAt) hold = (int) (rate * 0.1);
            else if (gateEnv > openAt * 0.63 && hold > 0) hold = (int) (rate * 0.1);
            const double target = hold > 0 ? 1.0 : 0.001;
            if (hold > 0) --hold;
            gateGain += (target > gateGain ? gateAttack : gateRelease) * (target - gateGain);

            for (int ch = 0; ch < 2; ++ch) {
                x[ch] *= gateGain;
                for (auto& band : eq) x[ch] = band.run(ch, x[ch]);
            }

            // de-esser de banda dividida (máximo 12 dB de reducción)
            const double s = std::max(std::abs(detector.processSample(0, x[0])),
                                      std::abs(detector.processSample(1, x[1])));
            sEnv += (s > sEnv ? sAttack : sRelease) * (s - sEnv);
            const double sOver = juce::Decibels::gainToDecibels(sEnv, -120.0) - now[deess];
            const double sGain = juce::Decibels::decibelsToGain(-juce::jlimit(0.0, 12.0, sOver * 0.75));
            for (int ch = 0; ch < 2; ++ch) {
                double lo = 0, hi = 0;
                split.processSample(ch, x[ch], lo, hi);
                x[ch] = lo + hi * sGain;
            }

            // compresor: umbral -18 dB, rodilla de 6 dB, compensación automática
            const double c = std::max(std::abs(x[0]), std::abs(x[1]));
            cEnv += (c > cEnv ? cAttack : cRelease) * (c - cEnv);
            const double over = juce::Decibels::gainToDecibels(cEnv, -120.0) + 18.0;
            const double knee = over <= -3 ? 0 : over >= 3 ? over : (over + 3) * (over + 3) / 12.0;
            const double slope = 1.0 - 1.0 / std::max(1.0f, now[comp]);
            const double gain = juce::Decibels::decibelsToGain(slope * (6.0 - knee)) * outGain;

            double l = x[0] * gain, r = x[1] * gain;
            limiter.process(l, r, 0.944);           // techo -0,5 dBFS

            const int size = (int) dry[0].size();
            dry[0][(size_t) dryPos] = rawL; dry[1][(size_t) dryPos] = rawR;
            dryPos = (dryPos + 1) % size;
            const double b = now[bypass];
            left[k] = (F) (l * (1 - b) + dry[0][(size_t) dryPos] * b);
            if (right != nullptr) right[k] = (F) (r * (1 - b) + dry[1][(size_t) dryPos] * b);
        }
    }
private:
    void update() {
        low.setCutoffFrequency(std::min((double) now[lowCut], rate * 0.4));
        high.setCutoffFrequency(std::min((double) now[highCut], rate * 0.45));
        eq[0].set(Biquad::peak, rate, 3500, 0.9, (now[clarity] - 50) * 0.12);
        eq[1].set(Biquad::peak, rate, 1000, 2.5, -now[nasal] * 0.08);
        eq[2].set(Biquad::peak, rate, 400, 1.6, -now[carton] * 0.1);
        eq[3].set(Biquad::peak, rate, 1900, 1.0, (now[fr] - 50) * 0.12);
        eq[4].set(Biquad::lowShelf, rate, 90, 0.707, (now[sub] - 50) * 0.12);
        eq[5].set(Biquad::peak, rate, 190, 0.8, (now[weight] - 50) * 0.12);
        eq[6].set(Biquad::highShelf, rate, 11000, 0.707, (now[air] - 50) * 0.16);
        inGain = juce::Decibels::decibelsToGain((double) now[input]) * (1.0 - 2.0 * now[phase]);
        outGain = juce::Decibels::decibelsToGain((double) now[output] + now[power]);
        openAt = juce::Decibels::decibelsToGain((double) now[gate], -120.0);
        auto coeff = [this](double seconds) { return 1 - std::exp(-1.0 / (rate * seconds)); };
        gateAttack = coeff(0.001); gateRelease = coeff(0.08); gateDecay = 1 - coeff(0.02);
        sAttack = coeff(0.001); sRelease = coeff(0.06); cAttack = coeff(0.008); cRelease = coeff(0.12);
    }
    double rate = 48000, inGain = 1, outGain = 1, openAt = 0.001, gateEnv = 0, gateGain = 1,
           sEnv = 0, cEnv = 0, gateAttack = 0, gateRelease = 0, gateDecay = 0,
           sAttack = 0, sRelease = 0, cAttack = 0, cRelease = 0;
    int hold = 0, dryPos = 0; unsigned tick = 0;
    Values now{};
    std::array<juce::SmoothedValue<double>, numParams> smooth;
    juce::dsp::StateVariableTPTFilter<double> low, high, detector;
    juce::dsp::LinkwitzRileyFilter<double> split;
    std::array<Biquad, 7> eq;
    Limiter limiter;
    std::vector<double> dry[2];
};
} // namespace felino
