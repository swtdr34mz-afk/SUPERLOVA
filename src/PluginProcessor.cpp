/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SUPERLOVA) */
#include "PluginProcessor.h"
#include "SwtdPresets.h"
#include "PluginEditor.h"
#include "SwtdWelcome.h"
#include <cmath>
#include "SwtdFolder.h"
#include "../common/SwtdReachXml.h"
#include "../dsp/EnvReach.h"

/* the ENV AMOUNT knobs: a project or a preset from before their longer reach is converted when it is read */
static bool isEnvAmount(const juce::String &id) { return id == "f_freq_env2" || id == "f_freq_env3"; }

/* ------------------------------------------------------------------------------- parameters --- */
juce::String snValueText(int i, float v)
{
    char t[48];
    sn_value_text(i, v, t, (int)sizeof t);
    return juce::String(t);
}

/* (settings of the instrument, not of the sound: a new program keeps them) */
static bool instrumentParam(int i) { return i >= P_INSTRUMENT; }

juce::AudioProcessorValueTreeState::ParameterLayout SnProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    std::vector<float> def((size_t)SN_NPARAM);
    sn_preset_values(0, def.data());          /* (a new instance opens with the INIT PATCH) */
    for (int i = 0; i < SN_NPARAM; i++) {
        const sn_param_t *d = sn_param_info(i);
        juce::ParameterID id{ d->id, 1 };
        float dv = instrumentParam(i) ? d->def : def[(size_t)i];
        if (d->kind == PK_CHOICE || d->kind == PK_SWITCH) {
            juce::StringArray ch;
            for (int k = 0; k < d->count; k++) ch.add(d->choice[k]);
            if (i >= P_OSC(0, 0) && i < P_RING(0, 0) && (i - P_OSC(0, 0)) % OP_COUNT == OP_SEMI)
                for (int k = 0; k < d->count; k++) ch.set(k, snValueText(i, (float)k));
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, d->name, ch, (int)std::lround(dv)));
        } else {
            layout.add(std::make_unique<juce::AudioParameterFloat>(
                id, d->name, juce::NormalisableRange<float>(0.0f, 1.0f), dv,
                juce::AudioParameterFloatAttributes().withStringFromValueFunction([i](float v, int) { return snValueText(i, v); })));
        }
    }
    return layout;
}

SnProcessor::SnProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "SUPERLOVA", createLayout())
{
    for (int i = 0; i < SN_NPARAM; i++) {
        params.push_back(apvts.getParameter(paramId(i)));
        raw.push_back(apvts.getRawParameterValue(paramId(i)));
        sent[i] = -1.0f;
    }
    for (auto &l : lfoShown) l.store(0);
    for (auto &k : keyDown) k.store(false);
    engine = sn_new(44100.0f);
    program = 0;
    uiScale.store(lastScale(false));
    uiScaleCompact.store(lastScale(true));
    uiLayout.store(lastLayout());
    uiPalette.store(lastPalette());
    keepLegacyBank();
    loadUserPresets();
    snapshotStored();
    setupRemote();
}

/* the phone remote: the filter, the amp and filter envelopes, the oscillators' mix and width, the effects,
 * ARP / LATCH, unison, glide, ALL OFF and the programs (< >) */
void SnProcessor::setupRemote()
{
    using K = swtd::remote::Kind;
    for (auto [id, label] : {std::pair{"f_freq", "Frequency"}, {"f_res", "Resonance"}, {"f_drive", "Overdrive"}, {"f_track", "Key Track"},
                             {"f_freq_env2", "Env 2 > Freq"}, {"f_freq_lfo1", "LFO 1 > Freq"}})
        remote.addParam(id, label, "FILTER");
    remote.addParam("vcm", "VCM", "FILTER");
    for (auto [id, label] : {std::pair{"e1_a", "Amp Attack"}, {"e1_d", "Amp Decay"}, {"e1_s", "Amp Sustain"}, {"e1_r", "Amp Release"},
                             {"e2_a", "Env 2 Attack"}, {"e2_d", "Env 2 Decay"}, {"e2_s", "Env 2 Sustain"}, {"e2_r", "Env 2 Release"}})
        remote.addParam(id, label, "ENVELOPES");
    for (auto [id, label] : {std::pair{"o1_mix", "Osc 1"}, {"o2_mix", "Osc 2"}, {"o3_mix", "Osc 3"}, {"n_mix", "Noise"},
                             {"o1_width", "Width 1"}, {"o1_sync", "Sync 1"}, {"l1_speed", "LFO 1 Speed"}, {"l2_speed", "LFO 2 Speed"}})
        remote.addParam(id, label, "OSCILLATORS");
    for (auto [id, label] : {std::pair{"dist", "Distortion"}, {"cho", "Chorus"}, {"dly", "Delay"}, {"dly_fb", "Feedback"},
                             {"rev", "Reverb"}, {"rev_decay", "Rev Decay"}, {"comb", "Comb"}, {"level", "Level"}})
        remote.addParam(id, label, "FX");
    remote.addParam("arp_on", "Arp", "PERFORM", K::toggle);
    remote.addParam("arp_latch", "Latch", "PERFORM", K::toggle);
    remote.addParam("arp_speed", "Arp Speed", "PERFORM");
    remote.addParam("uni_detune", "Detune", "PERFORM");
    remote.addParam("glide", "Glide", "PERFORM");
    remote.addAction("alloff", "All Off", "PERFORM", [this] { panicRequest = 1; }, K::pad);
    remote.setPresetHooks([this](int d) {
                              const int n = numPatches();
                              if (n > 0)
                                  loadPatch((juce::jlimit(0, n - 1, program) + d + n) % n);
                          },
                          [this] { return getProgramName(program); });
    remote.start();
}


static juce::File settingsFile()
{
    return swtd::folder::of("SUPERLOVA").getChildFile("settings.xml");
}
float SnProcessor::lastScale(bool compact)
{
    if (auto xml = juce::XmlDocument::parse(settingsFile()))
        if (const double s = xml->getDoubleAttribute(compact ? "uiScaleCompact" : "uiScale", 0.0); s > 0.0)
            return (float)juce::jlimit(0.3, 1.2, s);
    return 0.0f;   /* (0: never set - the editor then takes 70 % of the screen at most) */
}
int SnProcessor::lastLayout()
{
    if (auto xml = juce::XmlDocument::parse(settingsFile())) return juce::jlimit(0, 1, xml->getIntAttribute("uiLayout", 1));
    return 1;
}
int SnProcessor::lastPalette()
{
    if (auto xml = juce::XmlDocument::parse(settingsFile())) return juce::jlimit(0, 1, xml->getIntAttribute("uiPalette", 0));
    return 0;
}
void SnProcessor::rememberUi(float s, float sc, int layout, int palette)
{
    juce::XmlElement xml("SUPERLOVASETTINGS");
    if (auto old = juce::XmlDocument::parse(settingsFile())) xml = *old;
    if (s > 0.0f) xml.setAttribute("uiScale", (double)juce::jlimit(0.3f, 1.2f, s));
    if (sc > 0.0f) xml.setAttribute("uiScaleCompact", (double)juce::jlimit(0.3f, 1.2f, sc));
    xml.setAttribute("uiLayout", layout);
    xml.setAttribute("uiPalette", palette);
    settingsFile().getParentDirectory().createDirectory();
    xml.writeTo(settingsFile());
}

SnProcessor::~SnProcessor() { sn_free(engine); }

bool SnProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void SnProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    const juce::ScopedLock sl(stateLock);
    glide.prepare(sampleRate, params);
    scratch.assign((size_t)juce::jmax(samplesPerBlock, 4096), 0.0f);
    sn_set_rate(engine, (float)sampleRate);
    for (int i = 0; i < SN_NPARAM; i++) sent[i] = -1.0f;
    sendParams(true);
    std::fill(std::begin(mpeHeld), std::end(mpeHeld), 0);   /* (a lost note-off must not switch MPE on later) */
}

void SnProcessor::sendParams(bool all)
{
    for (int i = 0; i < SN_NPARAM; i++) {
        float v = raw[(size_t)i]->load();
        if (all || v != sent[i]) { if (!glide.to(i, v, all)) sn_param(engine, i, v); sent[i] = v; }
    }
    glide.settle([&](int i, float v) { sn_param(engine, i, v); });
}

void SnProcessor::setValue(int i, float v)
{
    auto *p = params[(size_t)i];
    p->setValueNotifyingHost(p->convertTo0to1(juce::jlimit(0.0f, sn_param_max(i), v)));
}

void SnProcessor::uiNote(int note, float vel)
{
    const juce::SpinLock::ScopedLockType sl(uiLock);
    if (uiEvents.size() < 128) uiEvents.push_back({ 0, note, vel });
}
void SnProcessor::uiWheel(float v)
{
    const juce::SpinLock::ScopedLockType sl(uiLock);
    if (uiEvents.size() < 128) uiEvents.push_back({ 1, 0, v });
}
void SnProcessor::uiBend(float v)
{
    const juce::SpinLock::ScopedLockType sl(uiLock);
    if (uiEvents.size() < 128) uiEvents.push_back({ 2, 0, v });
}

/* ------------------------------------------------------------------------------------ MIDI --- */
void SnProcessor::handleMidi(const juce::MidiMessage &m)
{
    /* a learned CC comes first (the fixed CCs below skip it); an MPE note's own CCs stay the note's */
    if (midiLearn.handle(m, *this, mpeOn && m.getChannel() >= 2))
        return;
    const int ch = m.getChannel();
    /* MPE switches itself on: the controller's MPE message (RPN 6 on channel 1), or notes held on two member
       channels (2..16) at once */
    if (ch >= 1 && ch <= 16) {
        if (m.isController()) {
            const int c = m.getControllerNumber(), v = m.getControllerValue();
            if (c == 101) mpeRpn[ch][0] = v;
            else if (c == 100) mpeRpn[ch][1] = v;
            else if (c == 6 && ch == 1 && mpeRpn[1][0] == 0 && mpeRpn[1][1] == 6) mpeOn = v > 0;
        } else if (ch >= 2 && m.isNoteOn()) {
            for (int c = 2; c <= 16; c++) if (c != ch && mpeHeld[c] > 0) mpeOn = true;
            mpeHeld[ch]++;
        } else if (ch >= 2 && m.isNoteOff() && mpeHeld[ch] > 0) mpeHeld[ch]--;
    }
    sn_mpe(engine, mpeOn.load() ? 1 : 0);
    if (m.isNoteOn()) { sn_note_on_ch(engine, m.getNoteNumber(), m.getFloatVelocity(), ch); keyDown[m.getNoteNumber() & 127].store(true); midiActivity.store(1); }
    else if (m.isNoteOff()) { sn_note_off(engine, m.getNoteNumber()); keyDown[m.getNoteNumber() & 127].store(false); }
    else if (m.isPitchWheel()) { float b = (float)(m.getPitchWheelValue() - 8192) / 8192.0f; sn_bend_ch(engine, b, ch); bendShown.store(b); }
    else if (m.isChannelPressure()) { float p = (float)m.getChannelPressureValue() / 127.0f; sn_pressure_ch(engine, p, ch); pressShown.store(p); }
    else if (m.isAftertouch()) sn_poly_pressure(engine, m.getNoteNumber(), (float)m.getAfterTouchValue() / 127.0f);
    else if (m.isController()) {
        int cc = m.getControllerNumber(), v = m.getControllerValue();
        if (cc == 1) { sn_modwheel(engine, (float)v / 127.0f); wheelShown.store((float)v / 127.0f); }
        else if (cc == 64 || cc == 121) sn_sustain(engine, cc == 64 && v >= 64);   /* (121: all controllers back - the pedal is up) */
        else if (cc == 74 && mpeOn.load() && ch >= 2) sn_slide(engine, ch, mpeSlide.map((float)v / 127.0f));   /* (MPE slide: that note's) */
        else if (cc == 74) sn_brightness(engine, (float)v / 127.0f);   /* (around the cutoff knob: never holds it) */
        else if (cc == 120 || cc == 123) { sn_all_off(engine); for (auto &k : keyDown) k.store(false); }
    } else if (m.isAllNotesOff()) sn_all_off(engine);
}

void SnProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals noDenormals;
    const juce::ScopedTryLock sl(stateLock);
    int n = buffer.getNumSamples();
    if (!sl.isLocked()) { buffer.clear(); return; }
    /* POWER off: once the fade is done, silence - no notes, nothing computed */
    const bool on = powerOn.load();
    if (!on && powerGain <= 0.0f) {
        if (!powerDark) { sn_all_off(engine); for (auto &k : keyDown) k.store(false); powerDark = true; }
        { const juce::SpinLock::ScopedTryLockType ul(uiLock); if (ul.isLocked()) uiEvents.clear(); }
        buffer.clear(); meter.store(0); voices.store(0);
        return;
    }
    powerDark = false;
    sendParams(false);
    sn_solo(engine, solo.load());
    if (panicRequest.exchange(0)) { sn_all_off(engine); for (auto &k : keyDown) k.store(false); }
    /* the host's tempo and place (the arpeggiator, the synced LFOs and delay) */
    double bpm = 0, ppq = 0; bool playing = false;
    if (auto *ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto q = pos->getPpqPosition()) ppq = *q;
            playing = pos->getIsPlaying();
        }
    hostBpm = bpm;
    sn_transport(engine, bpm, ppq, playing ? 1 : 0);
    {
        const juce::SpinLock::ScopedTryLockType ul(uiLock);
        if (ul.isLocked()) {
            for (auto &e : uiEvents) {
                if (e.type == 0) {
                    if (e.v > 0) { sn_note_on(engine, e.a, e.v); keyDown[e.a & 127].store(true); }
                    else { sn_note_off(engine, e.a); keyDown[e.a & 127].store(false); }
                } else if (e.type == 1) { sn_modwheel(engine, e.v); wheelShown.store(e.v); }
                else { sn_bend(engine, e.v); bendShown.store(e.v); }
            }
            uiEvents.clear();
        }
    }
    float *l = buffer.getWritePointer(0);
    float *r = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    if (!r) { if (scratch.size() < (size_t)n) scratch.resize((size_t)n); r = scratch.data(); }
    int pos = 0;
    auto render = [&](int from, int len) {
        glide.render(len, [&](int i, float v) { sn_param(engine, i, v); },
                     [&](int at, int k) { sn_render(engine, l + from + at, r + from + at, k); });
    };
    for (const auto meta : midi) {
        int at = juce::jlimit(0, n, meta.samplePosition);
        if (at > pos) { render(pos, at - pos); pos = at; }
        handleMidi(meta.getMessage());
    }
    if (pos < n) render(pos, n - pos);
    if (buffer.getNumChannels() == 1) for (int i = 0; i < n; i++) l[i] = 0.5f * (l[i] + r[i]);
    for (int c = 2; c < buffer.getNumChannels(); c++) buffer.clear(c, 0, n);
    /* (POWER switched: a 20 ms fade, no click) */
    if (!on || powerGain < 1.0f) {
        const float step = 1.0f / (0.02f * (float)juce::jmax(8000.0, getSampleRate()));
        float *rr = buffer.getNumChannels() > 1 ? r : nullptr;
        for (int i = 0; i < n; i++) {
            powerGain = on ? juce::jmin(1.0f, powerGain + step) : juce::jmax(0.0f, powerGain - step);
            l[i] *= powerGain;
            if (rr) rr[i] *= powerGain;
        }
    }
    meter.store(sn_level(engine));
    voices.store(sn_active(engine));
    overload.store(sn_overload(engine));
    polyLimit.store(sn_poly_limit(engine));
    arpStep.store(sn_arp_step(engine));
    for (int k = 0; k < SN_NLFO; k++) lfoShown[k].store(sn_lfo_now(engine, k));
}

/* -------------------------------------------------------------------------------- programs --- */
void SnProcessor::programValues(int index, std::vector<float> &v)
{
    v.resize((size_t)SN_NPARAM);
    if (index < SN_NPRESETS) sn_preset_values(index, v.data());
    else if (index - SN_NPRESETS < (int)userPresets.size()) v = userPresets[(size_t)(index - SN_NPRESETS)].v;
    else sn_preset_values(0, v.data());
}

void SnProcessor::setCurrentProgram(int index)
{
    /* from the host: the program it already shows is no change (it echoes its own value back, after a state too) */
    if (index < 0 || index >= SN_NPRESETS || index == getCurrentProgram()) return;
    loadPatch(index);
}

void SnProcessor::loadPatch(int index)
{
    if (index < 0 || index >= numPatches()) return;
    program = index;
    if (index < SN_NPRESETS) hostProgram = index;
    comparing = false;
    std::vector<float> v;
    programValues(index, v);
    for (int i = 0; i < SN_NPARAM; i++) {
        if (instrumentParam(i)) continue;
        auto *p = params[(size_t)i];
        p->setValueNotifyingHost(p->convertTo0to1(v[(size_t)i]));
    }
    snapshotStored();
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

void SnProcessor::snapshotStored()
{
    stored.resize((size_t)SN_NPARAM);
    for (int i = 0; i < SN_NPARAM; i++) stored[(size_t)i] = value(i);
}

bool SnProcessor::edited() const
{
    if (stored.size() != (size_t)SN_NPARAM) return false;
    for (int i = 0; i < P_INSTRUMENT; i++) if (std::abs(value(i) - stored[(size_t)i]) > 1e-4f) return true;
    return false;
}

void SnProcessor::toggleCompare()
{
    if (!comparing) {
        edits.resize((size_t)SN_NPARAM);
        for (int i = 0; i < SN_NPARAM; i++) edits[(size_t)i] = value(i);
        for (int i = 0; i < P_INSTRUMENT; i++) setValue(i, stored[(size_t)i]);
        comparing = true;
    } else {
        for (int i = 0; i < P_INSTRUMENT; i++) setValue(i, edits[(size_t)i]);
        comparing = false;
    }
}

void SnProcessor::copyOsc(int from, int to)
{
    if (from == to || from < 0 || to < 0 || from >= SN_NOSC || to >= SN_NOSC) return;
    for (int p = 0; p < OP_COUNT; p++) setValue(P_OSC(to, p), value(P_OSC(from, p)));
}

const juce::String SnProcessor::getProgramName(int index)
{
    if (index >= 0 && index < SN_NPRESETS) return SN_PRESETS[index].name;
    if (index >= SN_NPRESETS && index < numPatches()) return userPresets[(size_t)(index - SN_NPRESETS)].name;
    return {};
}

juce::File SnProcessor::presetFolder()
{
    return swtd::folder::of("SUPERLOVA").getChildFile("Programs");
}

/* the factory is now the INIT PATCH and three SIGNATURE sounds; a player who had the plugin before keeps the old bank,
 * written once as their own into the Legacy folder (new players start without it). Their own are never touched. */
void SnProcessor::keepLegacyBank()
{
    bool usedBefore = settingsFile().existsAsFile() || presetFolder().getParentDirectory().isDirectory();
    if (!welcome::firstRun("SUPERLOVA", usedBefore))
        return;
    auto folder = presetFolder().getChildFile("Legacy");
    if (!folder.createDirectory())
        return;
    std::vector<float> v((size_t)SN_NPARAM);
    for (int k = 0; k < SN_NLEGACY; k++) {
        sn_legacy_values(k, v.data());
        juce::XmlElement xml("SUPERLOVAPROGRAM");
        xml.setAttribute("name", juce::String(SN_LEGACY[k].name));
        xml.setAttribute("version", 1);
        swtd::reach::mark(xml);
        for (int i = 0; i < P_INSTRUMENT; i++) xml.setAttribute(sn_param_info(i)->id, (double)v[(size_t)i]);
        auto f = folder.getChildFile(juce::String(k + 1).paddedLeft('0', 3) + " " + juce::File::createLegalFileName(SN_LEGACY[k].name) + ".slova");
        if (!f.existsAsFile())
            xml.writeTo(f);
    }
}

void SnProcessor::loadUserPresets()
{
    userPresets.clear();
    userCategories.clear();
    /* every subfolder is a category (Bass, Pads ...); loose files first, the old bank (Legacy) last */
    auto files = swtd::presets::files(presetFolder(), "*.slova");
    std::vector<float> def((size_t)SN_NPARAM);
    sn_preset_values(0, def.data());
    for (auto &f : files)
        if (auto xml = swtd::reach::upgraded(juce::XmlDocument::parse(f), ENV_REACH, isEnvAmount)) {
            if (!xml->hasTagName("SUPERLOVAPROGRAM")) continue;
            UserPreset u;
            u.name = xml->getStringAttribute("name", f.getFileNameWithoutExtension());
            u.v.resize((size_t)SN_NPARAM);
            /* (by the parameters' ids: a later version's new parameters take INIT's values) */
            for (int i = 0; i < SN_NPARAM; i++)
                u.v[(size_t)i] = juce::jlimit(0.0f, sn_param_max(i), (float)xml->getDoubleAttribute(sn_param_info(i)->id, def[(size_t)i]));
            userPresets.push_back(std::move(u));
            userCategories.push_back(swtd::presets::categoryOf(f, presetFolder()));
        }
}

int SnProcessor::savePreset(const juce::String &name)
{
    auto clean = name.trim().substring(0, 16);
    if (clean.isEmpty()) return -1;
    juce::XmlElement xml("SUPERLOVAPROGRAM");
    xml.setAttribute("name", clean);
    xml.setAttribute("version", 1);
    swtd::reach::mark(xml);
    for (int i = 0; i < P_INSTRUMENT; i++) xml.setAttribute(sn_param_info(i)->id, (double)value(i));
    auto folder = presetFolder();
    folder.createDirectory();
    if (!xml.writeTo(folder.getChildFile(juce::File::createLegalFileName(clean) + ".slova"))) return -1;
    loadUserPresets();
    for (size_t i = 0; i < userPresets.size(); i++)
        if (userPresets[i].name == clean) {
            program = SN_NPRESETS + (int)i;
            comparing = false;
            snapshotStored();
            updateHostDisplay(ChangeDetails().withProgramChanged(true));
            return program;
        }
    return -1;
}

/* ----------------------------------------------------------------------------------- state --- */
void SnProcessor::getStateInformation(juce::MemoryBlock &dest)
{
    auto state = apvts.copyState();
    mpeSlide.save(state);
    midiLearn.save(state, *this);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    xml->setAttribute("program", program);
    xml->setAttribute("hostProgram", hostProgram);
    xml->setAttribute("patchName", patchName(program));
    if (uiScale.load() > 0.0f) xml->setAttribute("uiScale", (double)uiScale.load());
    xml->setAttribute("mpe", mpeOn.load());
    xml->setAttribute("power", powerOn.load());
    if (uiScaleCompact.load() > 0.0f) xml->setAttribute("uiScaleCompact", (double)uiScaleCompact.load());
    xml->setAttribute("uiLayout", uiLayout.load());
    xml->setAttribute("uiPalette", uiPalette.load());
    swtd::reach::mark(*xml);
    copyXmlToBinary(*xml, dest);
}

void SnProcessor::setStateInformation(const void *data, int size)
{
    std::unique_ptr<juce::XmlElement> xml(swtd::reach::upgraded(getXmlFromBinary(data, size), ENV_REACH, isEnvAmount));
    if (!xml || !xml->hasTagName(apvts.state.getType())) return;
    program = juce::jlimit(0, numPatches() - 1, xml->getIntAttribute("program", 1));
    mpeOn.store(xml->getBoolAttribute("mpe", false));
    powerOn.store(xml->getBoolAttribute("power", true));
    hostProgram = juce::jlimit(0, SN_NPRESETS - 1, xml->getIntAttribute("hostProgram", program < SN_NPRESETS ? program : 0));
    if (program < SN_NPRESETS) hostProgram = program;
    /* a user patch: found by its name (the folder may have changed since) */
    auto savedName = xml->getStringAttribute("patchName");
    if (savedName.isNotEmpty() && program >= SN_NPRESETS && patchName(program) != savedName)
        for (int i = SN_NPRESETS; i < numPatches(); i++)
            if (patchName(i) == savedName) { program = i; break; }
    uiScale.store(xml->getDoubleAttribute("uiScale", 0.0) > 0.0 ? (float)juce::jlimit(0.3, 1.2, xml->getDoubleAttribute("uiScale")) : lastScale(false));
    uiScaleCompact.store(xml->getDoubleAttribute("uiScaleCompact", 0.0) > 0.0 ? (float)juce::jlimit(0.3, 1.2, xml->getDoubleAttribute("uiScaleCompact")) : lastScale(true));
    uiLayout.store(juce::jlimit(0, 1, xml->getIntAttribute("uiLayout", lastLayout())));
    uiPalette.store(juce::jlimit(0, 1, xml->getIntAttribute("uiPalette", lastPalette())));
    auto mlState = juce::ValueTree::fromXml(*xml);
    mpeSlide.load(mlState);
    midiLearn.load(mlState, *this);
    apvts.replaceState(mlState);
    comparing = false;
    std::vector<float> v;
    programValues(program, v);
    stored = v;
}

namespace { struct UiKeep {
    juce::SharedResourcePointer<sn_ui::UiResources> r0;
};

} // namespace

juce::AudioProcessorEditor *SnProcessor::createEditor() {
    /* the drawn panel (knobs, keys, textures) kept while the plugin is loaded, not only while a window is open:
       closing and opening the editor draws nothing again (freed with this instance, on the message thread) */
    if (!uiKeep) uiKeep = std::make_shared<UiKeep>(); return new SnEditor(*this); }

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new SnProcessor(); }
