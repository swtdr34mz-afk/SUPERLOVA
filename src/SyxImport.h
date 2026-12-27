/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SUPERLOVA) */
#pragma once
/* "Import programs...": Superlova's own files (and zips of them) as everywhere (PatchFolderIO.h), and besides them a
 * Supernova II's SysEx dumps (.syx, or a MIDI file holding them): a single program goes in with the loose ones, a
 * bank's programs into folders by their category on the synth (Bass, Pad ...), named with their place there (A000). */
#include "PatchFolderIO.h"
extern "C" {
#include "../dsp/snsyx.h"
}

namespace syximport
{
inline bool isDump(const juce::File &f) { return f.hasFileExtension("syx;mid;midi"); }

/* a dump's programs into the folder, as .slova files */
inline void importDump(const juce::File &file, const juce::File &folder, pfio::Result &r)
{
    juce::MemoryBlock mb;
    if (file.getSize() > (16 << 20)) { r.other++; return; }
    if (!file.loadFileAsData(mb)) { r.failed++; return; }
    sn_syx_prog_t *p = nullptr;
    const int n = sn_syx_read((const uint8_t *)mb.getData(), mb.getSize(), &p);
    const std::unique_ptr<sn_syx_prog_t, void (*)(void *)> owned(p, std::free);
    if (n == 0) { r.other++; return; }
    std::vector<float> v((size_t)SN_NPARAM);
    for (int k = 0; k < n; k++) {
        juce::String name(p[k].name);
        if (name.isEmpty()) name = "NO NAME";
        sn_syx_values(p + k, v.data());
        juce::XmlElement xml("SUPERLOVAPROGRAM");
        xml.setAttribute("name", name);
        xml.setAttribute("version", 1);
        for (int i = 0; i < P_INSTRUMENT; i++) xml.setAttribute(sn_param_info(i)->id, (double)v[(size_t)i]);
        auto stem = juce::File::createLegalFileName(name).trim();   /* (a name may be all "???") */
        if (stem.isEmpty()) stem = "NO NAME";
        auto dest = folder;
        if (n > 1) {
            dest = folder.getChildFile(sn_syx_category(p + k));
            const bool placed = p[k].bank >= 0;
            stem = (placed ? juce::String::charToString((juce::juce_wchar)('A' + p[k].bank)) : juce::String())
                 + juce::String(placed ? p[k].slot : k + 1).paddedLeft('0', 3) + " " + stem;
        }
        if (!dest.createDirectory()) { r.failed++; continue; }
        const auto text = xml.toString();
        pfio::put(dest, stem + ".slova", juce::MemoryBlock(text.toRawUTF8(), text.getNumBytesAsUTF8()), r);
    }
}

inline pfio::Result importFiles(const juce::Array<juce::File> &files, const juce::File &folder)
{
    juce::Array<juce::File> own;
    for (auto &f : files)
        if (!isDump(f)) own.add(f);
    auto r = pfio::importFiles(own, folder, ".slova");
    for (auto &f : files)
        if (isDump(f)) importDump(f, folder, r);
    return r;
}

/* as pfio::choose, with the dumps */
inline void choose(juce::Component &owner, const juce::File &folder, std::function<void()> reload)
{
    auto home = juce::File::getSpecialLocation(juce::File::userHomeDirectory);
    auto start = home.getChildFile("Downloads").isDirectory() ? home.getChildFile("Downloads") : home;
    auto fc = std::make_shared<juce::FileChooser>("Import programs (.slova, .zip, or Supernova II .syx / .mid)", start,
                                                  "*.slova;*.zip;*.syx;*.mid;*.midi", true, false, &pfio::window(owner));
    juce::Component::SafePointer<juce::Component> sp(&owner);
    fc->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                        | juce::FileBrowserComponent::canSelectMultipleItems,
                    [fc, sp, folder, reload](const juce::FileChooser &c) mutable {
                        auto files = c.getResults();
                        if (!files.isEmpty()) {
                            auto r = importFiles(files, folder);
                            if (sp != nullptr) {
                                if (r.added > 0) reload();
                                pfio::tell(*sp, "IMPORT", pfio::summary(r, "program"));
                            }
                        }
                        juce::MessageManager::callAsync([keep = std::move(fc)] {});   /* (the chooser goes after its own callback) */
                    });
}
} // namespace syximport
