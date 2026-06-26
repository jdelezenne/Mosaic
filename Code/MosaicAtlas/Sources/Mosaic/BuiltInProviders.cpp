#include "Mosaic/BuiltinProviders.hpp"

namespace Mosaic
{
    // Lazy-load VGA 8x16 ROM font (256 glyphs * 16 bytes). File name expected: Fonts/vga-rom-font.16
    static Vector<uint8> const& loadVgaRomFont8x16()
    {
        static Vector<uint8> font;
        static bool attempted = false;
        if (attempted)
        {
            return font;
        }

        attempted = true;

        // Use SystemService to get proper resource path
        if (auto* systemService = MOSAIC_SERVICE(SystemService))
        {
            String const fontPath = systemService->getResourcePath("Fonts/vga-rom-font.16");
            std::ifstream in(fontPath, std::ios::binary);
            if (in.is_open())
            {
                font.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
            }
        }

        return font;
    }

//     // AudioDocumentProvider
// 
//     Vector<String> AudioDocumentProvider::getExtensions() const
//     {
//         if (extensionService == nullptr)
//             return {};
//         return extensionService->getExtensions("sound");
//     }
// 
//     std::unique_ptr<View> AudioDocumentProvider::createDocumentView(String const& path) const
//     {
//         if (extensionService == nullptr)
//             return nullptr;
// 
//         auto rd16 = [](Vector<uint8> const& d, size_t off) -> uint16_t
//         {
//             return static_cast<uint16_t>(d[off] | (static_cast<uint16_t>(d[off + 1]) << 8));
//         };
//         auto rd32 = [](Vector<uint8> const& d, size_t off) -> uint32
//         {
//             return (uint32)d[off] | ((uint32)d[off + 1] << 8) | ((uint32)d[off + 2] << 16) | ((uint32)d[off + 3] << 24);
//         };
// 
//         auto makeViewFromSound = [&](AudioData&& sdata) -> std::unique_ptr<View>
//         {
//             auto provider = std::make_unique<RawAudioProvider>(std::move(sdata));
//             String const viewId = String("document.audio_") + StringUtilities::toString(rand());
//             RawAudioProvider* rawPtr = provider.release();
//             return std::make_unique<AudioView>(viewId, path, rawPtr);
//         };
// 
//         // Container path handling for Doom WAD DS*/DP* entries
//         auto sep = path.findFirst("!/");
//         if (sep != String::noPosition)
//         {
//             String archive = path.substring(0, sep);
//             String entry = path.substring(sep + 2);
//             Provider* base = extensionService->getProviderForFile(archive, "archive");
//             if (ArchiveProvider* archiveProvider = dynamic_cast<ArchiveProvider*>(base))
//             {
//                 if (archiveProvider->openArchive(archive))
//                 {
//                     Vector<uint8> data = archiveProvider->readEntryData(entry);
// 
//                     if (!data.isEmpty())
//                     {
//                         String entryUpper = StringUtilities::toUpper(entry);
//                         // Try DS (digital) first
//                         bool isDS = (entryUpper.findLast("DS", 0) == 0) || (data.getCount() >= 8 && rd16(data, 0) == 3);
//                         if (isDS && data.getCount() >= 8)
//                         {
//                             uint16_t fmt = rd16(data, 0);
//                             (void)fmt;
//                             uint16_t sampleRate = rd16(data, 2);
//                             uint32 totalBytes = rd32(data, 4);
//                             size_t const header = 8;
//                             size_t const available = data.getCount() > header ? (data.getCount() - header) : 0;
//                             // Total includes 32 padding bytes (16 leading + 16 trailing) according to DMX spec
//                             size_t expectedDataWithPads = static_cast<size_t>(totalBytes);
//                             size_t payloadWithPads = std::min(available, expectedDataWithPads);
//                             size_t payload = payloadWithPads >= 32 ? (payloadWithPads - 32) : payloadWithPads; // be tolerant
//                             // Source layout: [16 pad][payload][16 pad]
//                             size_t payloadStart = header + 16;
// 
//                             if (header + payloadWithPads <= data.getCount() && payloadStart + payload <= data.getCount())
//                             {
//                                 AudioData s;
//                                 s.info.sampleRate = static_cast<int>(sampleRate);
//                                 s.info.numChannels = 1;
//                                 s.info.numFrames = static_cast<int64>(payload);
//                                 s.info.bitsPerSample = 8;
//                                 s.info.sourceFormat = SampleFormat::Int8;
//                                 s.info.isFloat = false;
//                                 s.samples.resize(payload);
//                                 for (size_t i = 0; i < payload; ++i)
//                                 {
//                                     uint8 u = data[payloadStart + i];
//                                     // 8-bit unsigned PCM centered at 128
//                                     s.samples[i] = (static_cast<int>(u) - 128) / 128.0f;
//                                 }
//                                 return makeViewFromSound(std::move(s));
//                             }
//                         }
//                         // Try DP (PC speaker)
//                         bool isDP = (entryUpper.findLast("DP", 0) == 0) || (data.getCount() >= 4 && rd16(data, 0) == 0);
//                         if (isDP && data.getCount() >= 4)
//                         {
//                             uint16_t fmt = rd16(data, 0);
//                             (void)fmt;
//                             uint16_t count = rd16(data, 2);
//                             size_t const headerSize = 4;
//                             size_t const have = data.getCount() - headerSize;
//                             size_t const n = std::min<size_t>(count, have);
//                             // Synthesize square wave at 11025 Hz output, 1/140s per step
//                             int const outRate = 11025;
//                             int const framesPerStep = static_cast<int>(std::round(outRate / 140.0));
//                             AudioData s;
//                             s.info.sampleRate = outRate;
//                             s.info.numChannels = 1;
//                             s.info.bitsPerSample = 32;
//                             s.info.sourceFormat = SampleFormat::Float32;
//                             s.info.isFloat = true;
//                             s.info.numFrames = static_cast<int64>(n) * framesPerStep;
//                             s.samples.resize(static_cast<size_t>(s.info.numFrames));
//                             size_t writeIndex = 0;
//                             double phase = 0.0;
//                             for (size_t i = 0; i < n; ++i)
//                             {
//                                 uint8 code = data[headerSize + i];
//                                 double freq = 0.0;
//                                 if (code == 0)
//                                 {
//                                     freq = 0.0; // rest
//                                 }
//                                 else
//                                 {
//                                     // Doom PC speaker scale: 24 notes per octave; code 33 -> A4 (440 Hz)
//                                     freq = 440.0 * std::pow(2.0, (static_cast<int>(code) - 33) / 24.0);
//                                 }
//                                 for (int f = 0; f < framesPerStep && writeIndex < s.samples.getCount(); ++f, ++writeIndex)
//                                 {
//                                     if (freq <= 0.0)
//                                     {
//                                         s.samples[writeIndex] = 0.0f;
//                                         continue;
//                                     }
//                                     // Square wave synthesis
//                                     double const period = static_cast<double>(outRate) / freq;
//                                     if (period <= 2.0)
//                                     {
//                                         s.samples[writeIndex] = 0.0f; // too high -> silence
//                                         continue;
//                                     }
//                                     double t = std::fmod(phase, period);
//                                     float v = (t < period * 0.5 ? 0.8f : -0.8f);
//                                     s.samples[writeIndex] = v;
//                                     phase += 1.0;
//                                     if (phase >= period)
//                                         phase -= period;
//                                 }
//                             }
//                             // Fill remaining with zeros if any
//                             while (writeIndex < s.samples.getCount())
//                                 s.samples[writeIndex++] = 0.0f;
//                             return makeViewFromSound(std::move(s));
//                         }
//                     }
//                 }
//             }
//         }
// 
//         // Fallback: delegate to registered sound providers (e.g., WAV)
//         Provider* const base = extensionService->getProviderForFile(path, "sound");
//         AudioProvider* const soundProvider = dynamic_cast<AudioProvider*>(base);
//         if (soundProvider == nullptr)
//             return nullptr;
//         String const viewId = String("document.audio_") + StringUtilities::toString(rand());
//         return std::make_unique<AudioView>(viewId, path, soundProvider);
//     }
// 
    // MusicDocumentProvider

    Vector<String> MusicDocumentProvider::getExtensions() const
    {
        if (extensionService == nullptr)
            return {};
        return extensionService->getExtensions("music");
    }

    std::unique_ptr<View> MusicDocumentProvider::createDocumentView(String const& path) const
    {
        if (extensionService == nullptr)
            return nullptr;

        // Container path handling for Doom WAD D_* MUS entries
        auto sep = path.findFirst("!/");
        if (sep != String::noPosition)
        {
            String archive = path.substring(0, sep);
            String entry = path.substring(sep + 2);
            Provider* base = extensionService->getProviderForFile(archive, "archive");
            if (ArchiveProvider* archiveProvider = dynamic_cast<ArchiveProvider*>(base))
            {
                if (archiveProvider->openArchive(archive))
                {
                    Vector<uint8> data = archiveProvider->readEntryData(entry);

                    if (!data.isEmpty())
                    {
                        // Prefer Doom MUS provider explicitly when present
                        Provider* named = extensionService->getProvider("DoomMusMusicProvider");
                        Provider* useProv = named != nullptr ? named : extensionService->getProviderForFile(path, "music");
                        if (auto* musicProvider = dynamic_cast<MusicProvider*>(useProv))
                        {
                            if (musicProvider->loadMusicFromMemory(data, data.getCount()))
                            {
                                AudioData pcm;
                                if (musicProvider->renderToAudioData(pcm, 44100, 2) && pcm.getIsValid())
                                {
                                    auto provider = std::make_unique<RawAudioProvider>(std::move(pcm));
                                    String const viewId = String("document.audio_") + StringUtilities::toString(rand());
                                    RawAudioProvider* rawPtr = provider.release();
                                    return std::make_unique<AudioView>(viewId, path, rawPtr);
                                }
                                // Fallback to metadata view
                                String const viewId = String("document.music_") + StringUtilities::toString(rand());
                                return std::make_unique<MusicView>(viewId, path, musicProvider);
                            }
                        }
                    }
                }
            }
        }

        Provider* const base = extensionService->getProviderForFile(path, "music");
        if (base == nullptr)
        {
            return nullptr;
        }

        auto* musicProvider = dynamic_cast<MusicProvider*>(base);
        if (musicProvider == nullptr)
        {
            return nullptr;
        }

        // Try to render to PCM and open in AudioView if available
        AudioData pcm;
        if (musicProvider->renderToAudioData(pcm, 44100, 2) && pcm.getIsValid())
        {
            auto provider = std::make_unique<RawAudioProvider>(std::move(pcm));
            String const viewId = String("document.audio_") + StringUtilities::toString(rand());
            RawAudioProvider* rawPtr = provider.release();
            return std::make_unique<AudioView>(viewId, path, rawPtr);
        }

        // Fallback: open metadata-only MusicView
        String const viewId = String("document.music_") + StringUtilities::toString(rand());
        return std::make_unique<MusicView>(viewId, path, musicProvider);
    }

    Vector<String> ImageDocumentProvider::getExtensions() const
    {
        if (extensionService == nullptr)
            return {};
        return extensionService->getExtensions("image");
    }

    std::unique_ptr<View> ImageDocumentProvider::createDocumentView(String const& path) const
    {
        if (extensionService == nullptr)
            return nullptr;

        // Synthetic handling for COLORMAP!N from containers (e.g., WAD)
        if (path.findFirst("COLORMAP!") != String::noPosition)
        {
            // Expect pattern: "/abs/archive.wad!/COLORMAP!N"
            auto sep = path.findFirst("!/");
            if (sep != String::noPosition)
            {
                String archive = path.substring(0, sep);
                String entry = path.substring(sep + 2);
                Provider* base = extensionService->getProviderForFile(archive, "archive");
                if (ArchiveProvider* archiveProvider = dynamic_cast<ArchiveProvider*>(base))
                {
                    if (archiveProvider->openArchive(archive))
                    {
                        // Read the specific COLORMAP!N data (256 bytes)
                        Vector<uint8> cmap = archiveProvider->readEntryData(entry);
                        // Try to load palette from PLAYPAL!0 in same archive
                        Vector<uint8> palData = archiveProvider->readEntryData("PLAYPAL!0");
                        Vector<uint8> palRGBA;
                        if (palData.getCount() >= 768)
                        {
                            palRGBA.resize(256 * 4);
                            for (int i = 0; i < 256; ++i)
                            {
                                uint8 r8 = palData[i * 3 + 0];
                                uint8 g8 = palData[i * 3 + 1];
                                uint8 b8 = palData[i * 3 + 2];
                                palRGBA[i * 4 + 0] = r8;
                                palRGBA[i * 4 + 1] = g8;
                                palRGBA[i * 4 + 2] = b8;
                                palRGBA[i * 4 + 3] = 255;
                            }
                        }

                        if (!cmap.isEmpty())
                        {
                            ImageData data;
                            data.info.width = 256;
                            data.info.height = static_cast<int>(cmap.getCount() / 256);

                            if (data.info.height <= 0)
                                data.info.height = 1;
                            data.info.channels = 1;
                            data.info.bitDepth = 8;
                            data.info.format = PixelFormat::Indexed8;
                            data.info.hasAlpha = false;
                            data.stride = data.info.width;
                            data.pixels = std::move(cmap);
                            data.dataSize = data.pixels.getCount();
                            data.paletteRGBA = std::move(palRGBA);

                            auto provider = std::make_unique<RawImageProvider>(std::move(data));
                            String const viewId = String("document.image_") + StringUtilities::toString(rand());
                            // Transfer ownership to view; keep provider alive externally by leak-safe trick
                            // But ImageView expects non-owning provider managed by ExtensionService. For now, store raw pointer and leak provider to avoid lifetime issues.
                            RawImageProvider* rawPtr = provider.release();
                            return std::make_unique<ImageView>(viewId, path, rawPtr);
                        }
                    }
                }
            }

            return nullptr;
        }

        // Default and WAD image decode path
        auto sep = path.findFirst("!/");
        if (sep != String::noPosition)
        {
            String archive = path.substring(0, sep);
            String entry = path.substring(sep + 2);
            Provider* base = extensionService->getProviderForFile(archive, "archive");
            if (ArchiveProvider* archiveProvider = dynamic_cast<ArchiveProvider*>(base))
            {
                if (archiveProvider->openArchive(archive))
                {
                    // TEXTUREX entries are not images directly; handle synthetic request pattern "TEXTURE1::NAME"
                    if (entry == "TEXTURE1" || entry == "TEXTURE2")
                    {
                        return nullptr;
                    }
                    auto dbl = entry.findFirst("::");

                    if (dbl != String::noPosition)
                    {
                        String texLump = entry.substring(0, dbl);
                        String texName = entry.substring(dbl + 2);
                        // Try full composition: PNAMES + TEXTUREx
                        Vector<uint8> pnames = archiveProvider->readEntryData("PNAMES");
                        Vector<String> patchNames;
                        if (pnames.getCount() >= 4)
                        {
                            uint32 count = static_cast<uint32>(pnames[0] | (pnames[1] << 8) | (pnames[2] << 16) | (pnames[3] << 24));
                            size_t ofs = 4;
                            for (uint32 i = 0; i < count && ofs + 8 <= pnames.getCount(); ++i, ofs += 8)
                            {
                                String nm(reinterpret_cast<char const*>(&pnames[ofs]), 8);
                                size_t q = nm.findFirstOf('\0');
                                if (q != String::noPosition)
                                    nm.resize(q);
                                size_t p = nm.find_last_not_of(' ');
                                if (p != String::noPosition)
                                    nm.resize(p + 1);
                                else
                                    nm.removeAll();
                                nm = StringUtilities::toUpper(nm);
                                patchNames.append(nm);
                            }
                        }
                        Vector<uint8> tex = archiveProvider->readEntryData(texLump);
                        if (tex.getCount() >= 4)
                        {
                            auto rd16 = [](Vector<uint8> const& d, size_t off) -> uint16_t
                            {
                                return static_cast<uint16_t>(d[off] | (static_cast<uint16_t>(d[off + 1]) << 8));
                            };
                            auto rd32 = [](Vector<uint8> const& d, size_t off) -> uint32
                            {
                                return (uint32)d[off] | ((uint32)d[off + 1] << 8) | ((uint32)d[off + 2] << 16) | ((uint32)d[off + 3] << 24);
                            };
                            uint32 numTextures = rd32(tex, 0);

                            if (tex.getCount() >= 4 + numTextures * 4)
                            {
                                for (uint32 i = 0; i < numTextures; ++i)
                                {
                                    uint32 tofs = rd32(tex, 4 + i * 4);
                                    if (tofs + 22 > tex.getCount())
                                        continue;
                                    String tname(reinterpret_cast<char const*>(&tex[tofs]), 8);
                                    size_t q = tname.findFirstOf('\0');
                                    if (q != String::noPosition)
                                        tname.resize(q);
                                    size_t p = tname.find_last_not_of(' ');
                                    if (p != String::noPosition)
                                        tname.resize(p + 1);
                                    else
                                        tname.removeAll();
                                    tname = StringUtilities::toUpper(tname);
                                    if (tname != texName)
                                        continue;
                                    uint32 masked = rd32(tex, tofs + 8);
                                    (void)masked;
                                    uint16_t tw = rd16(tex, tofs + 12);
                                    uint16_t th = rd16(tex, tofs + 14);
                                    // skip columndirectory (4 bytes)
                                    uint16_t patchcount = rd16(tex, tofs + 20);
                                    size_t po = tofs + 22;
                                    if (tw == 0 || th == 0 || tw > 4096 || th > 4096)
                                        break;
                                    // Prepare RGBA target
                                    Vector<uint8> palData = archiveProvider->readEntryData("PLAYPAL!0");
                                    Vector<uint8> palRGBA(256 * 4, 0);
                                    if (palData.getCount() >= 768)
                                    {
                                        for (int pi = 0; pi < 256; ++pi)
                                        {
                                            palRGBA[pi * 4 + 0] = palData[pi * 3 + 0];
                                            palRGBA[pi * 4 + 1] = palData[pi * 3 + 1];
                                            palRGBA[pi * 4 + 2] = palData[pi * 3 + 2];
                                            palRGBA[pi * 4 + 3] = 255;
                                        }
                                    }
                                    Vector<uint8> rgba(static_cast<size_t>(tw) * th * 4, 0);
                                    auto blitPatch = [&](int dstx, int dsty, Vector<uint8> const& lump)
                                    {
                                        if (lump.getCount() < 8)
                                            return;
                                        uint16_t pw = rd16(lump, 0);
                                        uint16_t ph = rd16(lump, 2);
                                        if (pw == 0 || ph == 0)
                                            return;
                                        size_t colTable = 8;
                                        for (uint16_t cx = 0; cx < pw; ++cx)
                                        {
                                            size_t colOfs = rd32(lump, colTable + cx * 4);
                                            if (colOfs >= lump.getCount())
                                                continue;
                                            size_t pcur = colOfs;
                                            while (pcur < lump.getCount())
                                            {
                                                uint8 top = lump[pcur++];
                                                if (top == 0xFF)
                                                    break;
                                                if (pcur >= lump.getCount())
                                                    break;
                                                uint8 count = lump[pcur++];
                                                if (pcur >= lump.getCount())
                                                    break; // skip dummy
                                                ++pcur;
                                                for (uint8 irow = 0; irow < count && pcur < lump.getCount(); ++irow)
                                                {
                                                    size_t y = static_cast<size_t>(top) + irow;
                                                    if (y < ph)
                                                    {
                                                        int tx = dstx + static_cast<int>(cx);
                                                        int ty = dsty + static_cast<int>(y);
                                                        if (tx >= 0 && ty >= 0 && tx < tw && ty < th)
                                                        {
                                                            uint8 idx = lump[pcur];
                                                            size_t di = (static_cast<size_t>(ty) * tw + static_cast<size_t>(tx)) * 4;
                                                            if (!palRGBA.isEmpty())
                                                            {
                                                                rgba[di + 0] = palRGBA[idx * 4 + 0];
                                                                rgba[di + 1] = palRGBA[idx * 4 + 1];
                                                                rgba[di + 2] = palRGBA[idx * 4 + 2];
                                                                rgba[di + 3] = 255;
                                                            }
                                                            else
                                                            {
                                                                rgba[di + 0] = idx;
                                                                rgba[di + 1] = idx;
                                                                rgba[di + 2] = idx;
                                                                rgba[di + 3] = 255;
                                                            }
                                                        }
                                                    }
                                                    ++pcur;
                                                }
                                                if (pcur < lump.getCount())
                                                    ++pcur; // skip trailing dummy
                                            }
                                        }
                                    };
                                    for (uint16_t pi = 0; pi < patchcount; ++pi)
                                    {
                                        if (po + 10 > tex.getCount())
                                            break;
                                        int16_t originx = static_cast<int16_t>(rd16(tex, po + 0));
                                        int16_t originy = static_cast<int16_t>(rd16(tex, po + 2));
                                        uint16_t patchIdx = rd16(tex, po + 4);
                                        // stepdir (2) and colormap(2) ignored
                                        po += 10;
                                        String patchName;
                                        if (patchIdx < patchNames.getCount())
                                            patchName = patchNames[patchIdx];
                                        if (!patchName.isEmpty())
                                        {
                                            Vector<uint8> patch = archiveProvider->readEntryData(patchName);
                                            if (!patch.isEmpty())
                                            {
                                                blitPatch(originx, originy, patch);
                                            }
                                        }
                                    }
                                    // Emit composed image
                                    ImageData data;
                                    data.info.width = tw;
                                    data.info.height = th;
                                    data.info.channels = 4;
                                    data.info.bitDepth = 8;
                                    data.info.format = PixelFormat::RGBA8;
                                    data.info.hasAlpha = true;
                                    data.stride = tw * 4;
                                    data.pixels = std::move(rgba);
                                    data.dataSize = data.pixels.getCount();
                                    auto provider2 = std::make_unique<RawImageProvider>(std::move(data));
                                    String const viewId2 = String("document.image_") + StringUtilities::toString(rand());
                                    RawImageProvider* rawPtr2 = provider2.release();
                                    return std::make_unique<ImageView>(viewId2, path, rawPtr2);
                                }
                            }
                        }
                        // Fallback: Try decode as a single patch with same name
                        Vector<uint8> patch = archiveProvider->readEntryData(texName);
                        if (!patch.isEmpty())
                        {
                            // fall through: treat as regular patch by adjusting entry
                            entry = texName;
                        }
                    }
                    // Special-case ENDOOM: 80x25 text mode with attribute bytes; render to RGBA using VGA 8x16 font when available
                    if (entry == "ENDOOM")
                    {
                        Vector<uint8> en = archiveProvider->readEntryData(entry);
                        // Expect 4000 bytes (80x25x2)
                        if (en.getCount() >= 80 * 25 * 2)
                        {
                            auto colorFrom4 = [](uint8 idx) -> Array<uint8, 4>
                            {
                                // 4-bit bg (hi nibble), 4-bit fg (lo nibble)
                                static uint32 const ega[16] = {
                                    0x000000FF, 0x0000AAFF, 0x00AA00FF, 0x00AAAAFF, 0xAA0000FF, 0xAA00AAFF, 0xAA5500FF, 0xAAAAAAFF, 0x555555FF, 0x5555FFFF, 0x55FF55FF, 0x55FFFFFF, 0xFF5555FF, 0xFF55FFFF, 0xFFFF55FF, 0xFFFFFFFF};
                                uint32 col = ega[idx & 0x0F];
                                return {static_cast<uint8>((col >> 24) & 0xFF), static_cast<uint8>((col >> 16) & 0xFF), static_cast<uint8>((col >> 8) & 0xFF), 0xFF};
                            };
                            int const w = 80 * 8;
                            int const h = 25 * 16;
                            Vector<uint8> rgba(static_cast<size_t>(w) * h * 4, 0);
                            Vector<uint8> const& vga = loadVgaRomFont8x16();
                            // Render per character cell: fill background, then draw ASCII 5x7 glyph hint for printable range; otherwise use block heuristics
                            for (int row = 0; row < 25; ++row)
                            {
                                for (int col = 0; col < 80; ++col)
                                {
                                    size_t idx = static_cast<size_t>(row) * 80 * 2 + static_cast<size_t>(col) * 2;
                                    uint8 ch = en[idx + 0];
                                    uint8 attr = en[idx + 1];
                                    uint8 fgIdx = static_cast<uint8>(attr & 0x0F);
                                    uint8 bgIdx = static_cast<uint8>((attr >> 4) & 0x07); // VGA background 3-bit, ignore blink
                                    auto fg = colorFrom4(fgIdx);
                                    auto bg = colorFrom4(bgIdx);
                                    int x0 = col * 8;
                                    int y0 = row * 16;
                                    // Background fill
                                    for (int y = 0; y < 16; ++y)
                                    {
                                        for (int x = 0; x < 8; ++x)
                                        {
                                            size_t di = (static_cast<size_t>(y0 + y) * w + static_cast<size_t>(x0 + x)) * 4;
                                            rgba[di + 0] = bg[0];
                                            rgba[di + 1] = bg[1];
                                            rgba[di + 2] = bg[2];
                                            rgba[di + 3] = bg[3];
                                        }
                                    }
                                    // Render glyph using VGA font if available
                                    if (vga.getCount() == 256u * 16u)
                                    {
                                        uint8 const* glyph = &vga[static_cast<size_t>(ch) * 16u];
                                        for (int gy = 0; gy < 16; ++gy)
                                        {
                                            uint8 rowBits = glyph[gy];
                                            for (int gx = 0; gx < 8; ++gx)
                                            {
                                                if (rowBits & (0x80 >> gx))
                                                {
                                                    size_t di = (static_cast<size_t>(y0 + gy) * w + static_cast<size_t>(x0 + gx)) * 4;
                                                    rgba[di + 0] = fg[0];
                                                    rgba[di + 1] = fg[1];
                                                    rgba[di + 2] = fg[2];
                                                    rgba[di + 3] = fg[3];
                                                }
                                            }
                                        }
                                    }
                                    else
                                    {
                                        // Fallback: draw a small block to indicate glyph when font missing
                                        for (int y = 0; y < 12; ++y)
                                            for (int x = 0; x < 6; ++x)
                                            {
                                                size_t di = (static_cast<size_t>(y0 + 2 + y) * w + static_cast<size_t>(x0 + 1 + x)) * 4;
                                                rgba[di + 0] = fg[0];
                                                rgba[di + 1] = fg[1];
                                                rgba[di + 2] = fg[2];
                                                rgba[di + 3] = fg[3];
                                            }
                                    }
                                }
                            }
                            ImageData data;
                            data.info.width = w;
                            data.info.height = h;
                            data.info.channels = 4;
                            data.info.bitDepth = 8;
                            data.info.format = PixelFormat::RGBA8;
                            data.info.hasAlpha = false;
                            data.stride = w * 4;
                            data.pixels = std::move(rgba);
                            data.dataSize = data.pixels.getCount();
                            auto providerEnd = std::make_unique<RawImageProvider>(std::move(data));
                            String const viewIdEnd = String("document.image_") + StringUtilities::toString(rand());
                            RawImageProvider* rawPtrEnd = providerEnd.release();
                            return std::make_unique<ImageView>(viewIdEnd, path, rawPtrEnd);
                        }
                    }

                    Vector<uint8> imageBuffer = archiveProvider->readEntryData(entry);
                    Vector<uint8> palData = archiveProvider->readEntryData("PLAYPAL!0");
                    Vector<uint8> palRGBA;

                    if (palData.getCount() >= 768)
                    {
                        palRGBA.resize(256 * 4);
                        for (int i = 0; i < 256; ++i)
                        {
                            uint8 r8 = palData[i * 3 + 0];
                            uint8 g8 = palData[i * 3 + 1];
                            uint8 b8 = palData[i * 3 + 2];
                            palRGBA[i * 4 + 0] = r8;
                            palRGBA[i * 4 + 1] = g8;
                            palRGBA[i * 4 + 2] = b8;
                            palRGBA[i * 4 + 3] = 255;
                        }
                    }

                    auto rd16 = [](Vector<uint8> const& d, size_t off) -> uint16_t
                    {
                        return static_cast<uint16_t>(d[off] | (static_cast<uint16_t>(d[off + 1]) << 8));
                    };

                    auto makeViewFromIndexed = [&](int width, int height, Vector<uint8> const& indices) -> std::unique_ptr<View>
                    {
                        ImageData data;
                        data.info.width = width;
                        data.info.height = height;
                        data.info.channels = 1;
                        data.info.bitDepth = 8;
                        data.info.format = PixelFormat::Indexed8;
                        data.info.hasAlpha = false;
                        data.stride = width;
                        data.pixels = indices;
                        data.dataSize = data.pixels.getCount();
                        data.paletteRGBA = palRGBA;
                        auto provider = std::make_unique<RawImageProvider>(std::move(data));
                        String const viewId = String("document.image_") + StringUtilities::toString(rand());
                        RawImageProvider* rawPtr = provider.release();
                        return std::make_unique<ImageView>(viewId, path, rawPtr);
                    };

                    // Flat 64x64
                    if (imageBuffer.getCount() == 64u * 64u)
                    {
                        return makeViewFromIndexed(64, 64, imageBuffer);
                    }
                    // Try decode patch
                    if (imageBuffer.getCount() >= 8)
                    {
                        uint16_t w = rd16(imageBuffer, 0);
                        uint16_t h = rd16(imageBuffer, 2);
                        if (w > 0 && h > 0 && w < 4096 && h < 4096)
                        {
                            size_t ofsTable = 8u + static_cast<size_t>(w) * 4u;

                            if (ofsTable <= imageBuffer.getCount())
                            {
                                Vector<uint8> indices(static_cast<size_t>(w) * static_cast<size_t>(h), 0);
                                Vector<uint8> alpha(static_cast<size_t>(w) * static_cast<size_t>(h), 0);
                                for (uint16_t cx = 0; cx < w; ++cx)
                                {
                                    size_t colOfs = static_cast<size_t>(imageBuffer[8 + cx * 4 + 0]) | (static_cast<size_t>(imageBuffer[8 + cx * 4 + 1]) << 8) | (static_cast<size_t>(imageBuffer[8 + cx * 4 + 2]) << 16) | (static_cast<size_t>(imageBuffer[8 + cx * 4 + 3]) << 24);
                                    if (colOfs >= imageBuffer.getCount())
                                        continue;
                                    size_t p = colOfs;
                                    while (p < imageBuffer.getCount())
                                    {
                                        uint8 top = imageBuffer[p++];
                                        if (top == 0xFF)
                                            break;
                                        if (p >= imageBuffer.getCount())
                                            break;
                                        uint8 count = imageBuffer[p++];
                                        if (p >= imageBuffer.getCount())
                                            break; // skip dummy
                                        ++p;
                                        for (uint8 i = 0; i < count && p < imageBuffer.getCount(); ++i)
                                        {
                                            size_t y = static_cast<size_t>(top) + i;
                                            if (y < h)
                                            {
                                                size_t idx = static_cast<size_t>(y) * w + cx;
                                                indices[idx] = imageBuffer[p];
                                                alpha[idx] = 255;
                                            }
                                            ++p;
                                        }
                                        if (p < imageBuffer.getCount())
                                            ++p; // skip trailing dummy
                                    }
                                }
                                // Convert to RGBA using palette and alpha mask
                                ImageData data;
                                data.info.width = w;
                                data.info.height = h;
                                data.info.channels = 4;
                                data.info.bitDepth = 8;
                                data.info.format = PixelFormat::RGBA8;
                                data.info.hasAlpha = true;
                                data.stride = w * 4;
                                data.pixels.resize(static_cast<size_t>(w) * h * 4);
                                for (size_t i = 0; i < indices.getCount(); ++i)
                                {
                                    uint8 idx = indices[i];
                                    uint8 a = alpha[i];
                                    size_t o = i * 4;
                                    if (palRGBA.getCount() == 256 * 4) // idx < 256 is always true for uint8
                                    {
                                        data.pixels[o + 0] = palRGBA[idx * 4 + 0];
                                        data.pixels[o + 1] = palRGBA[idx * 4 + 1];
                                        data.pixels[o + 2] = palRGBA[idx * 4 + 2];
                                        data.pixels[o + 3] = a;
                                    }
                                    else
                                    {
                                        data.pixels[o + 0] = 0;
                                        data.pixels[o + 1] = 0;
                                        data.pixels[o + 2] = 0;
                                        data.pixels[o + 3] = a;
                                    }
                                }
                                auto provider = std::make_unique<RawImageProvider>(std::move(data));
                                String const viewId = String("document.image_") + StringUtilities::toString(rand());
                                RawImageProvider* rawPtr = provider.release();
                                return std::make_unique<ImageView>(viewId, path, rawPtr);
                            }
                        }
                    }
                }
            }
        }
        // Default: delegate to registered image providers
        Provider* const base = extensionService->getProviderForFile(path, "image");
        ImageProvider* const imageProvider = dynamic_cast<ImageProvider*>(base);
        if (imageProvider == nullptr)
            return nullptr;
        String const viewId = String("document.image_") + StringUtilities::toString(rand());
        return std::make_unique<ImageView>(viewId, path, imageProvider);
    }

    // PaletteDocumentProvider
    Vector<ViewTypeInfo> PaletteDocumentProvider::getViews() const
    {
        ViewTypeInfo info;
        info.id = "document.palette";
        info.title = "Palette";
        info.icon = "🎨";
        info.category = ViewCategory::Document;
        info.isMultiInstance = true;
        info.isUserCreatable = false;
        info.hasMenuEntry = false;
        info.description = "View color palettes";
        return {info};
    }

    Vector<String> PaletteDocumentProvider::getExtensions() const
    {
        return {"palette"};
    }

    std::unique_ptr<View> PaletteDocumentProvider::createDocumentView(String const& path) const
    {
        // Try to detect container path like "/abs/wad/path!/PLAYPAL!0"
        auto exclam = path.findFirst("!/");
        Vector<uint8> pal;
        if (exclam != String::noPosition && extensionService != nullptr)
        {
            String archive = path.substring(0, exclam);
            String entry = path.substring(exclam + 2);
            Provider* base = extensionService->getProviderForFile(archive, "archive");
            if (ArchiveProvider* archiveProvider = dynamic_cast<ArchiveProvider*>(base))
            {
                // Open (or switch) the shared provider to this archive and read the entry
                if (archiveProvider->openArchive(archive))
                {
                    pal = archiveProvider->readEntryData(entry);
                    // Do not close here; provider is shared with views
                }
            }
        }
        else
        {
            // Filesystem fallback
            std::ifstream in(path, std::ios::binary);
            if (in.is_open())
            {
                pal.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
            }
        }
        String const viewId = String("document.palette_") + StringUtilities::toString(rand());
        return std::make_unique<PaletteView>(viewId, path, pal);
    }
}
