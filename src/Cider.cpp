// Cider - a guitar distortion for the MPC by Ml Dean.
// The voicing constants in model_params.h were fitted to measurements of a
// hardware distortion pedal (see fit/ for the scripts).
//
// Chain (at 4x the host rate):
//   input clip -> 2 high-pass -> low-pass -> mid peak -> gain -> clip 1 ->
//   low-pass -> clip 2 -> high-pass -> low-pass -> peak -> tone shelf
// then the noise gate and the volume at the host rate.
//
// Blend mixes in the untouched input. That dry path is delayed like the
// oversampling filters and goes through three all-pass filters (flat level),
// which turn its phase with the distortion's, so the lows do not thin out.

#include "mpc_plugin.h"
#include "model_params.h"

#include <cmath>
#include <cstring>

namespace {

enum ParamIndex { kVolume = 0, kTone, kGate, kGain, kInput, kBlend, kNumParams };

constexpr int   kOS    = 4;
constexpr int   kTaps  = 16;                 // FIR taps per phase
constexpr int   kFir   = kOS * kTaps;
constexpr int   kBlock = 64;
constexpr int   kDryDelay = 15;              // up + down FIR, in host samples
constexpr double kAlignHz[3] = { 209.0, 209.0, 1060.0 };
constexpr double kPi   = 3.14159265358979323846;
constexpr float kMakeup = 4.0f;              // +12 dB over the measured pedal level

struct Coef { float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };

Coef make(double b0, double b1, double b2, double a0, double a1, double a2)
{
    Coef c;
    c.b0 = (float)(b0 / a0); c.b1 = (float)(b1 / a0); c.b2 = (float)(b2 / a0);
    c.a1 = (float)(a1 / a0); c.a2 = (float)(a2 / a0);
    return c;
}
double warp(double f, double fs) { return std::tan(kPi * (f < 0.45 * fs ? f : 0.45 * fs) / fs); }
double omega(double f, double fs) { return 2.0 * kPi * (f < 0.45 * fs ? f : 0.45 * fs) / fs; }
Coef lp1(double f, double fs) { double k = warp(f, fs); return make(k, k, 0, 1 + k, k - 1, 0); }
Coef hp1(double f, double fs) { double k = warp(f, fs); return make(1, -1, 0, 1 + k, k - 1, 0); }
Coef peakEq(double f, double q, double db, double fs)
{
    double A = std::pow(10.0, db / 40), w = omega(f, fs), al = std::sin(w) / (2 * q), c = std::cos(w);
    return make(1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
}
Coef lp2(double f, double q, double fs)
{
    double w = omega(f, fs), al = std::sin(w) / (2 * q), c = std::cos(w);
    return make((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
}
Coef ap1(double f, double fs) { double k = warp(f, fs), c = (k - 1) / (k + 1); return make(c, 1, 0, 1, c, 0); }
Coef shelf(double f, double db, double fs)
{
    double G = std::pow(10.0, db / 20), k = warp(f, fs), s = std::sqrt(G);
    return make(G + k * s, k * s - G, 0, 1 + k * s, k * s - 1, 0);
}

struct State
{
    float z1 = 0, z2 = 0;
    inline float run(const Coef& c, float x)
    {
        float y = c.b0 * x + z1;
        z1 = c.b1 * x - c.a1 * y + z2;
        z2 = c.b2 * x - c.a2 * y;
        return y;
    }
};

// x / (1 + |x|^n)^(1/n) from a table (pow is too slow per sample).
struct Clipper
{
    static constexpr int kSize = 4096;
    static constexpr float kMax = 16.0f;
    float t[kSize + 2];
    void build(double n)
    {
        for (int i = 0; i < kSize + 2; ++i)
        {
            // square-law spacing: fine steps near zero, where the curve bends
            double u = (double)i / kSize; double x = u * u * kMax;
            t[i] = (float)(x / std::pow(1.0 + std::pow(x, n), 1.0 / n));
        }
    }
    inline float operator()(float x) const
    {
        float a = std::fabs(x);
        float y = t[kSize];
        if (a < kMax)
        {
            float p = std::sqrt(a * (1.0f / kMax)) * kSize;
            int i = (int)p;
            y = t[i] + (p - i) * (t[i + 1] - t[i]);
        }
        return x < 0 ? -y : y;
    }
};

inline float inputClip(float x)              // asymmetric, 4th order knee
{
    float c = x >= 0 ? model::cp : model::cn;
    float u = x / c, u2 = u * u;
    return x / std::sqrt(std::sqrt(1.0f + u2 * u2));
}

struct Channel
{
    State pre[4], mid, post[4];
    float up[2 * kTaps] = {}, down[2 * kFir] = {};
    int upPos = 0, downPos = 0;
    State ap[3];
    float dly[kDryDelay] = {};
    int dlyPos = 0;
};

} // namespace

class Cider : public mpc::Plugin
{
public:
    Cider() : mpc::Plugin(makeInfo())
    {
        addParam(mpc::floatParam("volume", "Volume", 0.0f, 10.0f, 5.0f, "", 1));
        addParam(mpc::floatParam("tone",   "Tone",   0.0f, 10.0f, 6.0f, "", 1));
        addParam(mpc::floatParam("gate",   "Gate",   0.0f, 10.0f, 3.5f, "", 1));
        addParam(mpc::floatParam("gain",   "Gain",   0.0f, 10.0f, 7.0f, "", 1));
        addParam(mpc::floatParam("input",  "Input", -24.0f, 24.0f, 0.0f, "dB", 1));
        addParam(mpc::floatParam("blend",  "Blend",  0.0f, 100.0f, 100.0f, "%", 0));
        clip1_.build(model::n1);
        clip2_.build(model::n2);
        buildFir();
    }

    void prepare(double sampleRate, int) override
    {
        fs_ = sampleRate;
        const double f = fs_ * kOS;
        using namespace model;
        preC_[0] = hp1(h1, f); preC_[1] = hp1(h2, f); preC_[2] = lp1(l1, f); preC_[3] = peakEq(mf, mq, mg, f);
        midC_ = lp1(lm, f);
        postC_[0] = hp1(hp, f); postC_[1] = lp2(lf, lq, f); postC_[2] = peakEq(pf, pq, pg, f);
        keyC_ = hp1(400.0, fs_);
        for (int i = 0; i < 3; ++i) alignC_[i] = ap1(kAlignHz[i], fs_);
        envFall_ = (float)std::exp(-1.0 / (0.030 * fs_));
        openRate_ = (float)(1.0 - std::exp(-1.0 / (0.001 * fs_)));
        closeRate_ = (float)(1.0 - std::exp(-1.0 / (0.040 * fs_)));
        reset();
    }

    void reset() override
    {
        for (Channel& c : ch_) c = Channel();
        env_ = 0; gateGain_ = 1; want_ = 1; tick_ = 0; key_ = State();
        updateTargets();
        drive_ = driveT_; level_ = levelT_; in_ = inT_;
        toneDb_ = toneT_;
        blend_ = blendT_;
        postC_[3] = shelf(model::sf, toneDb_, fs_ * kOS);
    }

    void process(mpc::ProcessContext& ctx) override
    {
        const int nch = mpc::clamp(ctx.numOutputs, 0, 2);
        if (nch == 0) return;
        const float* src[2];
        for (int c = 0; c < 2; ++c)
            src[c] = (ctx.inputs && c < ctx.numInputs) ? ctx.inputs[c] : nullptr;
        updateTargets();
        const float gate = get(kGate);
        // full-open threshold on the high-passed input; 0 = gate off
        const float thr = gate > 0.05f ? std::pow(10.0f, (model::gate0 + model::gateStep * gate) / 20.0f) : 0.0f;

        float in[2][kBlock], raw[2][kBlock], key[kBlock], g[kBlock];
        for (int start = 0; start < ctx.numFrames; start += kBlock)
        {
            const int n = ctx.numFrames - start < kBlock ? ctx.numFrames - start : kBlock;
            bool mono = nch == 2;
            for (int i = 0; i < n; ++i)
            {
                in_ += 0.02f * (inT_ - in_);
                for (int c = 0; c < nch; ++c)
                {
                    float x = src[c] ? src[c][start + i] : 0.0f;
                    if (!(x > -16.0f && x < 16.0f)) x = 0.0f;       // also catches NaN
                    raw[c][i] = x;
                    in[c][i] = x * in_;
                }
                key[i] = in[0][i];
                if (nch == 2)
                {
                    mono = mono && in[0][i] == in[1][i];
                    key[i] = 0.5f * (in[0][i] + in[1][i]);
                }
            }
            // gate: a downward expander that listens to the high-passed input
            // (the pedal reacts less to low notes) and acts after the distortion
            for (int i = 0; i < n; ++i)
            {
                const float k = std::fabs(key_.run(keyC_, key[i] + 1.0e-18f));
                env_ = k > env_ ? k : env_ * envFall_;
                if ((tick_++ & 15) == 0)
                    want_ = (thr <= 0.0f || env_ >= thr) ? 1.0f : std::pow(env_ / thr, 1.8f);
                gateGain_ += (want_ > gateGain_ ? openRate_ : closeRate_) * (want_ - gateGain_);
                if (gateGain_ < 1.0e-5f) gateGain_ = 0.0f;
                g[i] = gateGain_;
            }
            if (std::fabs(toneT_ - toneDb_) > 0.01f)
            {
                toneDb_ += 0.25f * (toneT_ - toneDb_);
                postC_[3] = shelf(model::sf, toneDb_, fs_ * kOS);
            }
            const float d0 = drive_, l0 = level_;
            drive_ += 0.25f * (driveT_ - drive_);
            level_ += 0.25f * (levelT_ - level_);
            const float dd = (drive_ - d0) / n, dl = (level_ - l0) / n;

            const float b0 = blend_;
            blend_ += 0.25f * (blendT_ - blend_);
            if (std::fabs(blendT_ - blend_) < 1.0e-4f) blend_ = blendT_;
            const float db = (blend_ - b0) / n;

            // dual mono input with identical history: do the work once
            const bool once = mono && same_;
            for (int c = 0; c < (once ? 1 : nch); ++c)
            {
                float* out = ctx.outputs[c] + start;
                distort(ch_[c], in[c], out, n, d0, dd);
                for (int i = 0; i < n; ++i) out[i] *= g[i] * (l0 + dl * i);
                // the dry path always runs, so turning Blend does not click
                Channel& s = ch_[c];
                const bool mix = b0 < 1.0f || blend_ < 1.0f;      // at 100 % the output is left untouched
                for (int i = 0; i < n; ++i)
                {
                    float d = s.dly[s.dlyPos];
                    s.dly[s.dlyPos] = raw[c][i];
                    if (++s.dlyPos == kDryDelay) s.dlyPos = 0;
                    for (int f = 0; f < 3; ++f) d = s.ap[f].run(alignC_[f], d);
                    if (mix) out[i] = d + (b0 + db * i) * (out[i] - d);
                }
            }
            if (once)
            {
                ch_[1] = ch_[0];
                std::memcpy(ctx.outputs[1] + start, ctx.outputs[0] + start, sizeof(float) * n);
            }
            same_ = mono && (once || same_);
        }
    }

private:
    void updateTargets()
    {
        using namespace model;
        const float gn = get(kGain);
        const float db = gn < 5.0f ? G0 + (G5 - G0) * gn / 5.0f : G5 + (G9 - G5) * (gn - 5.0f) / 4.2f;
        driveT_ = std::pow(10.0f, db / 20.0f);
        const float tn = get(kTone);
        toneT_ = tn < 6.0f ? T0 + (T6 - T0) * tn / 6.0f : T6 + (T10 - T6) * (tn - 6.0f) / 4.0f;
        const float v = get(kVolume) / 5.0f;            // taper assumed, only 5 was measured
        levelT_ = std::pow(10.0f, lvl / 20.0f) * kMakeup * v * v;
        inT_ = std::pow(10.0f, get(kInput) / 20.0f);
        blendT_ = get(kBlend) / 100.0f;
    }

    void buildFir()                                     // windowed sinc, cut just under Nyquist
    {
        double sum = 0;
        for (int i = 0; i < kFir; ++i)
        {
            double t = i - (kFir - 1) / 2.0, x = 2 * kPi * 0.115 * t;
            double s = t == 0 ? 1.0 : std::sin(x) / x;
            double w = 0.42 - 0.5 * std::cos(2 * kPi * (i + 0.5) / kFir) + 0.08 * std::cos(4 * kPi * (i + 0.5) / kFir);
            fir_[i] = (float)(s * w); sum += s * w;
        }
        for (float& h : fir_) h = (float)(h / sum);
    }

    void distort(Channel& s, const float* in, float* out, int n, float drive, float dDrive)
    {
        const float bias = model::bias, off = clip1_(bias);
        const float g2 = std::pow(10.0f, model::g2 / 20.0f);
        // second stage: biased and with unequal ceilings, which gives the even harmonics
        const float b2 = model::b2, a2 = model::a2;
        auto stage2 = [&](float v) { return v >= 0 ? clip2_(v) : a2 * clip2_(v / a2); };
        const float off2 = stage2(b2);
        for (int i = 0; i < n; ++i)
        {
            s.upPos = s.upPos ? s.upPos - 1 : kTaps - 1;
            s.up[s.upPos] = s.up[s.upPos + kTaps] = in[i];
            const float d = drive + dDrive * i;
            for (int p = 0; p < kOS; ++p)
            {
                float x = 0;
                for (int k = 0; k < kTaps; ++k) x += fir_[p + k * kOS] * s.up[s.upPos + k];
                float u = inputClip(x * kOS) + 1.0e-18f;
                for (int f = 0; f < 4; ++f) u = s.pre[f].run(preC_[f], u);
                u = clip1_(u * d + bias) - off;
                u = s.mid.run(midC_, u);
                u = stage2(u * g2 + b2) - off2;
                for (int f = 0; f < 4; ++f) u = s.post[f].run(postC_[f], u);
                s.downPos = s.downPos ? s.downPos - 1 : kFir - 1;
                s.down[s.downPos] = s.down[s.downPos + kFir] = u;
            }
            float y = 0;
            const float* z = s.down + s.downPos;
            for (int k = 0; k < kFir; ++k) y += fir_[k] * z[k];
            out[i] = y;
        }
    }

    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo info;
        info.name         = "Cider";
        info.vendor       = "Ml Dean";
        info.uniqueId     = MPC_FOURCC('M', 'I', '1', 'J');
        info.version      = 1300;
        info.isInstrument = false;
        info.numInputs    = 2;
        info.numOutputs   = 2;
        info.tailSamples  = 4410;
        return info;
    }

    Channel ch_[2];
    Clipper clip1_, clip2_;
    Coef preC_[4], midC_, postC_[4];
    float fir_[kFir];
    double fs_ = 44100.0;
    float drive_ = 1, driveT_ = 1, level_ = 0, levelT_ = 0, in_ = 1, inT_ = 1, toneDb_ = 0, toneT_ = 0;
    float env_ = 0, envFall_ = 0, gateGain_ = 1, openRate_ = 1, closeRate_ = 1;
    float blend_ = 1, blendT_ = 1;
    Coef alignC_[3];
    State key_;
    Coef keyC_;
    float want_ = 1;
    unsigned tick_ = 0;
    bool same_ = true;
};

MPC_PLUGIN_ENTRY(Cider)
