#include "Pomme.h"
#include "PommeFiles.h"
#include "PommeSound.h"
#include "Utilities/memstream.h"
#include "Utilities/bigendianstreams.h"
#include <Utilities/StringUtils.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <unordered_map>
#include <vector>

using namespace Pomme::Sound;

enum SoundResourceType
{
	kSoundResourceType_Standard		= 0x0001,
	kSoundResourceType_HyperCard	= 0x0002,
	// "po" marker in big-endian SInt16 form to avoid compiler-dependent multi-char literals.
	kSoundResourceType_Pomme		= 0x706F,	// Pomme extension: only sampled data, no command list
};

//-----------------------------------------------------------------------------
// 'snd ' resource header

struct SampledSoundHeader
{
	UInt32	zero;
	union						// the meaning of union this is decided by the encoding type
	{
		SInt32	stdSH_nBytes;
		SInt32	cmpSH_nChannels;
		SInt32	extSH_nChannels;
	};
	UnsignedFixed	fixedSampleRate;
	UInt32	loopStart;
	UInt32	loopEnd;
	Byte	encoding;
	Byte	baseFrequency;		 // 0-127, see Table 2-2, IM:S:2-43
};

static_assert(sizeof(SampledSoundHeader) >= 22 && sizeof(SampledSoundHeader) <= 24,
			  "unexpected SampledSoundHeader size");

constexpr int kSampledSoundHeaderLength = 22;
constexpr const char* kSampledSoundHeaderPackFormat = ">IiIIIbb";

enum SampledSoundEncoding
{
	kSampledSoundEncoding_stdSH		= 0x00,		// standard sound header (noncompressed 8-bit mono sample data)
	kSampledSoundEncoding_cmpSH		= 0xFE,		// compressed sound header
	kSampledSoundEncoding_extSH		= 0xFF,		// extended sound header (noncompressed 8/16-bit mono or stereo)
};

//-----------------------------------------------------------------------------
// IM:S:2-58 "MyGetSoundHeaderOffset"

OSErr GetSoundHeaderOffset(SndListHandle sndHandle, long* offset)
{
	memstream sndStream((Ptr) *sndHandle, GetHandleSize((Handle) sndHandle));
	Pomme::BigEndianIStream f(sndStream);

	// Read header
	SInt16 format = f.Read<SInt16>();
	switch (format)
	{
		case kSoundResourceType_Standard:
		{
			SInt16 modifierCount = f.Read<SInt16>();
			SInt16 synthType = f.Read<SInt16>();
			UInt32 initBits = f.Read<UInt32>();

			if (1 != modifierCount)
				TODOFATAL2("only 1 modifier per 'snd ' is supported");

			if (5 != synthType)
				TODOFATAL2("only sampledSynth 'snd ' is supported");

			if (initBits & initMACE6)
				TODOFATAL2("MACE-6 not supported yet");

			break;
		}

		case kSoundResourceType_HyperCard:
			f.Skip(2);  // Skip reference count (for application use)
			break;

		case kSoundResourceType_Pomme:
			*offset = 2;
			// return now - our own sound resources just have sampled data, no commands
			return noErr;

		default:
			return badFormat;
	}

	// Now read sound commands
	SInt16 nCmds = f.Read<SInt16>();
	//LOG << nCmds << " commands\n";
	for (; nCmds >= 1; nCmds--)
	{
		UInt16 cmd = f.Read<UInt16>();
		f.Skip(2); // SInt16 param1
		SInt32 param2 = f.Read<SInt32>();
		cmd &= 0x7FFF; // See IM:S:2-75
		// When a sound command contained in an 'snd ' resource has associated sound data,
		// the high bit of the command is set. This changes the meaning of the param2 field of the
		// command from a pointer to a location in RAM to an offset value that specifies the offset
		// in bytes from the resource's beginning to the location of the associated sound data (such
		// as a sampled sound header).
		if (cmd == bufferCmd || cmd == soundCmd)
		{
			*offset = param2;
			return noErr;
		}
	}

	TODOMINOR2("didn't find offset in snd resource");
	return badFormat;
}

//-----------------------------------------------------------------------------

void Pomme::Sound::GetSoundInfo(const Ptr sndhdr, SampledSoundInfo& info)
{
	// Check if this snd resource is in Pomme's internal format.
	// If so, the resource's header is a raw SampledSoundInfo record,
	// which lets us bypass the parsing of a real Mac snd resource.
	if (0 == memcmp("POMM", sndhdr, 4))
	{
		memcpy(&info, sndhdr+4, sizeof(SampledSoundInfo));
		info.dataStart = sndhdr+4+sizeof(SampledSoundInfo);
		return;
	}

	// It's a real Mac snd resource. Parse it.

	// Prep the BE reader on the header.
	memstream headerInput(sndhdr, kSampledSoundHeaderLength + 42);
	Pomme::BigEndianIStream f(headerInput);

	// Read in SampledSoundHeader and unpack it.
	SampledSoundHeader header;
	f.Read(reinterpret_cast<char*>(&header), kSampledSoundHeaderLength);
	UnpackStructs(kSampledSoundHeaderPackFormat, kSampledSoundHeaderLength, 1, reinterpret_cast<char*>(&header));

	if (header.zero != 0)
	{
		// The first field can be a pointer to the sampled-sound data.
		// In practice it's always gonna be 0.
		TODOFATAL2("expected 0 at the beginning of an snd");
	}

	memset(&info, 0, sizeof(info));

	info.sampleRate = static_cast<uint32_t>(header.fixedSampleRate) / 65536.0;
	info.baseNote = header.baseFrequency;
	info.loopStart = header.loopStart;
	info.loopEnd = header.loopEnd;

	switch (header.encoding)
	{
		case kSampledSoundEncoding_stdSH:
			info.compressionType = 'raw ';  // unsigned (in AIFF-C files, 'NONE' means signed!)
			info.isCompressed = false;
			info.bigEndian = kIsBigEndianNative;  // just use the native endianness for this
			info.codecBitDepth = 8;
			info.nChannels = 1;
			info.nPackets = header.stdSH_nBytes;
			info.dataStart = sndhdr + f.Tell();
			info.compressedLength = header.stdSH_nBytes;
			info.decompressedLength = info.compressedLength;
			break;

		case kSampledSoundEncoding_cmpSH:
		{
			info.nPackets = f.Read<int32_t>();
			f.Skip(14);		// skip AIFFSampleRate(10), markerChunk(4)
			info.compressionType = f.Read<uint32_t>();
			f.Skip(20);		// skip futureUse2(4), stateVars(4), leftOverSamples(4), compressionID(2), packetSize(2), snthID(2)

			if (info.compressionType == 0)  // Assume MACE-3
			{
				// Assume MACE-3. It should've been set in the init options in the snd pre-header,
				// but Nanosaur doesn't actually init the sound channels for MACE-3. So I guess the Mac
				// assumes by default that any unspecified compression is MACE-3.
				// If it wasn't MACE-3, it would've been caught by GetSoundHeaderOffset.
				info.compressionType = 'MAC3';
			}

			std::unique_ptr<Pomme::Sound::Codec> codec = Pomme::Sound::GetCodec(info.compressionType);

			info.isCompressed = true;
			info.bigEndian = kIsBigEndianNative;  // just use the native endianness for this
			info.nChannels = header.cmpSH_nChannels;
			info.dataStart = sndhdr + f.Tell();
			info.codecBitDepth = codec->AIFFBitDepth();
			info.compressedLength   = info.nChannels * info.nPackets * codec->BytesPerPacket();
			info.decompressedLength = info.nChannels * info.nPackets * codec->SamplesPerPacket() * 2;
			break;
		}

		case kSampledSoundEncoding_extSH:
		{
			info.nPackets = f.Read<int32_t>();
			f.Skip(22);		// skip AIFFSampleRate(10), markerChunk(4), instrumentChunks(10), AESRecording(4)
			info.codecBitDepth = f.Read<int16_t>();
			f.Skip(14);		// skip futureUse1(2), futureUse2(4), futureUse3(4), futureUse4(4)

			info.isCompressed = false;
			info.bigEndian = true;
			info.compressionType = info.codecBitDepth == 8 ? 'raw ' : 'twos';  // unsigned if 8-bit, signed if 16-bit!
			info.nChannels = header.extSH_nChannels;
			info.dataStart = sndhdr + f.Tell();
			info.compressedLength = header.extSH_nChannels * info.nPackets * info.codecBitDepth / 8;
			info.decompressedLength = info.compressedLength;
			break;
		}

		default:
			TODOFATAL2("unsupported snd header encoding " << (int)header.encoding);
	}
}

//-----------------------------------------------------------------------------

void Pomme::Sound::GetSoundInfoFromSndResource(Handle sndHandle, SampledSoundInfo& info)
{
	long offsetToHeader;

	GetSoundHeaderOffset((SndListHandle) sndHandle, &offsetToHeader);

	Ptr sndhdr = (Ptr) (*sndHandle) + offsetToHeader;

	GetSoundInfo(sndhdr, info);
}

SndListHandle Pomme::Sound::SampledSoundInfo::MakeStandaloneResource(char** dataOffsetOut) const
{
	const char* data = dataStart;

	SampledSoundInfo info = *this;

	Handle h = NewHandleClear(2 + 4 + sizeof(info) + compressedLength);
	Ptr p = *h;

	memcpy(p, "poPOMM", 6);		// "po": see kSoundResourceType_Pomme; "POMM": see GetSoundInfo
	p += 6;

	info.dataStart = p + sizeof(info);
	memcpy(p, &info, sizeof(info));
	p += sizeof(info);

	if (data != nullptr)
	{
		memcpy(p, data, info.compressedLength);
	}

	if (dataOffsetOut != nullptr)
	{
		*dataOffsetOut = p;
	}

	return (SndListHandle) h;
}

//-----------------------------------------------------------------------------
// Extension: load AIFF file as resource

namespace
{
	struct AtomRange
	{
		uint32_t type = 0;
		size_t payload = 0;
		size_t end = 0;
	};

	struct QtmaSampleToChunkEntry
	{
		uint32_t firstChunk = 0;		// zero-based
		uint32_t samplesPerChunk = 0;
	};

	struct QtmaTrack
	{
		uint32_t timeScale = 600;
		std::vector<uint8_t> bytes;
	};

	struct QtmaPartState
	{
		uint8_t volume = 127;
		uint16_t pan = 0x0180;
		uint32_t instrument = 0;
	};

	struct MidiChannelState
	{
		uint8_t volume = 100;
		uint8_t pan = 64;
		uint8_t program = 0;
	};

	struct MidiTempoChange
	{
		uint64_t tick = 0;
		uint32_t microsecondsPerQuarter = 500000;
	};

	struct MidiTempoSegment
	{
		uint64_t tick = 0;
		uint32_t microsecondsPerQuarter = 500000;
		uint64_t startMicroseconds = 0;
	};

	enum class QtmaWaveform : uint8_t
	{
		Sine,
		Triangle,
		Square,
		Saw,
		Noise,
	};

	struct PendingMidiNote
	{
		uint64_t startTick = 0;
		uint8_t pitch = 60;
		float leftGain = 0.0f;
		float rightGain = 0.0f;
		QtmaWaveform waveform = QtmaWaveform::Sine;
		uint32_t noiseSeed = 0;
	};

	struct QtmaSynthNote
	{
		uint32_t startTick = 0;
		uint32_t lengthTicks = 0;
		uint8_t pitch = 60;
		float leftGain = 0.0f;
		float rightGain = 0.0f;
		QtmaWaveform waveform = QtmaWaveform::Sine;
		uint32_t noiseSeed = 0;
	};

	constexpr double kTwoPi = 6.28318530717958647692;
	constexpr uint16_t kQtmaCenterPan = 0x0180;
	constexpr int kQtmaFallbackRenderSampleRate = 22050;
	constexpr uint32_t kMidiRenderTimeScale = 1000000;

	static bool ReadU16BE(const std::vector<uint8_t>& bytes, size_t offset, uint16_t& out)
	{
		if (offset + 2 > bytes.size())
		{
			return false;
		}

		out = (static_cast<uint16_t>(bytes[offset]) << 8)
			| static_cast<uint16_t>(bytes[offset + 1]);
		return true;
	}

	static bool ReadU32BE(const std::vector<uint8_t>& bytes, size_t offset, uint32_t& out)
	{
		if (offset + 4 > bytes.size())
		{
			return false;
		}

		out = (static_cast<uint32_t>(bytes[offset]) << 24)
			| (static_cast<uint32_t>(bytes[offset + 1]) << 16)
			| (static_cast<uint32_t>(bytes[offset + 2]) << 8)
			| static_cast<uint32_t>(bytes[offset + 3]);
		return true;
	}

	static bool ReadVariableLengthQuantity(const std::vector<uint8_t>& bytes, size_t& cursor, size_t end, uint32_t& out)
	{
		out = 0;
		for (int i = 0; i < 4; i++)
		{
			if (cursor >= end)
			{
				return false;
			}

			const uint8_t byte = bytes[cursor++];
			out = (out << 7) | static_cast<uint32_t>(byte & 0x7Fu);
			if ((byte & 0x80u) == 0)
			{
				return true;
			}
		}

		return false;
	}

	static bool ReadStreamBytesPreservingPosition(std::istream& stream, std::vector<uint8_t>& outBytes)
	{
		const auto restorePos = stream.tellg();
		auto restoreStreamPosition = [&]()
		{
			stream.clear();
			if (restorePos != std::streampos(-1))
			{
				stream.seekg(restorePos, std::ios::beg);
			}
		};

		stream.clear();
		stream.seekg(0, std::ios::end);
		const std::streamoff size = stream.tellg();
		if (size <= 0)
		{
			restoreStreamPosition();
			return false;
		}

		stream.seekg(0, std::ios::beg);
		outBytes.resize(static_cast<size_t>(size));
		stream.read(reinterpret_cast<char*>(outBytes.data()), static_cast<std::streamsize>(size));
		if (!stream.good())
		{
			restoreStreamPosition();
			return false;
		}

		restoreStreamPosition();
		return true;
	}

	static bool StreamStartsWithBytes(std::istream& stream, std::initializer_list<uint8_t> prefix)
	{
		if (prefix.size() == 0)
		{
			return false;
		}

		const auto restorePos = stream.tellg();
		auto restoreStreamPosition = [&]()
		{
			stream.clear();
			if (restorePos != std::streampos(-1))
			{
				stream.seekg(restorePos, std::ios::beg);
			}
		};

		stream.clear();
		stream.seekg(0, std::ios::beg);
		for (uint8_t expected : prefix)
		{
			int value = stream.get();
			if (value == std::char_traits<char>::eof() || static_cast<uint8_t>(value) != expected)
			{
				restoreStreamPosition();
				return false;
			}
		}

		restoreStreamPosition();
		return true;
	}

	static bool StreamLooksLikeAIFF(std::istream& stream)
	{
		const auto restorePos = stream.tellg();
		auto restoreStreamPosition = [&]()
		{
			stream.clear();
			if (restorePos != std::streampos(-1))
			{
				stream.seekg(restorePos, std::ios::beg);
			}
		};

		stream.clear();
		stream.seekg(0, std::ios::beg);
		char header[12] = {};
		stream.read(header, sizeof(header));
		if (stream.gcount() != static_cast<std::streamsize>(sizeof(header)))
		{
			restoreStreamPosition();
			return false;
		}

		restoreStreamPosition();
		return std::memcmp(header, "FORM", 4) == 0
			&& (std::memcmp(header + 8, "AIFF", 4) == 0 || std::memcmp(header + 8, "AIFC", 4) == 0);
	}

	static bool StreamLooksLikeMP3(std::istream& stream)
	{
		if (StreamStartsWithBytes(stream, { 'I', 'D', '3' }))
		{
			return true;
		}

		const auto restorePos = stream.tellg();
		auto restoreStreamPosition = [&]()
		{
			stream.clear();
			if (restorePos != std::streampos(-1))
			{
				stream.seekg(restorePos, std::ios::beg);
			}
		};

		stream.clear();
		stream.seekg(0, std::ios::beg);
		int first = stream.get();
		int second = stream.get();
		restoreStreamPosition();

		if (first == std::char_traits<char>::eof() || second == std::char_traits<char>::eof())
		{
			return false;
		}

		return static_cast<uint8_t>(first) == 0xFFu
			&& (static_cast<uint8_t>(second) & 0xE0u) == 0xE0u;
	}

	static bool StreamLooksLikeStandardMidi(std::istream& stream)
	{
		return StreamStartsWithBytes(stream, { 'M', 'T', 'h', 'd' });
	}

	// QTMA stores pan as a 16-bit controller value. Oberin's music assets use
	// 0x0180 for centered playback; reading only the high byte mis-decoded center
	// pan as "1", which rendered nearly the entire soundtrack in the left speaker.
	static float DecodeQtmaPan(uint16_t rawPan)
	{
		const float normalized = static_cast<float>(static_cast<int>(rawPan) - static_cast<int>(kQtmaCenterPan))
			/ static_cast<float>(kQtmaCenterPan);
		return std::clamp(normalized, -1.0f, 1.0f);
	}

	static float DecodeMidiPan(uint8_t rawPan)
	{
		return std::clamp((static_cast<float>(rawPan) - 64.0f) / 64.0f, -1.0f, 1.0f);
	}

	static void ComputeStereoGains(float gain, float normalizedPan, float& outLeftGain, float& outRightGain)
	{
		outLeftGain = gain * std::sqrt(0.5f * (1.0f - normalizedPan));
		outRightGain = gain * std::sqrt(0.5f * (1.0f + normalizedPan));
	}

	static int GetQtmaRenderSampleRate()
	{
		const double mixerSampleRate = Pomme::Sound::GetMixerSampleRate();
		if (mixerSampleRate <= 0.0)
		{
			return kQtmaFallbackRenderSampleRate;
		}

		return std::max(1, static_cast<int>(std::lround(mixerSampleRate)));
	}

	static bool ReadU64BE(const std::vector<uint8_t>& bytes, size_t offset, uint64_t& out)
	{
		uint32_t hi = 0;
		uint32_t lo = 0;
		if (!ReadU32BE(bytes, offset, hi) || !ReadU32BE(bytes, offset + 4, lo))
		{
			return false;
		}

		out = (static_cast<uint64_t>(hi) << 32) | static_cast<uint64_t>(lo);
		return true;
	}

	static bool ParseAtomHeader(const std::vector<uint8_t>& bytes, size_t offset, AtomRange& outAtom)
	{
		uint32_t atomSize32 = 0;
		uint32_t atomType = 0;
		if (!ReadU32BE(bytes, offset, atomSize32) || !ReadU32BE(bytes, offset + 4, atomType))
		{
			return false;
		}

		uint64_t atomSize = atomSize32;
		size_t headerSize = 8;

		if (atomSize32 == 1)
		{
			uint64_t extendedSize = 0;
			if (!ReadU64BE(bytes, offset + 8, extendedSize))
			{
				return false;
			}

			atomSize = extendedSize;
			headerSize = 16;
		}
		else if (atomSize32 == 0)
		{
			atomSize = bytes.size() - offset;
		}

		if (atomSize < headerSize)
		{
			return false;
		}

		const uint64_t end = static_cast<uint64_t>(offset) + atomSize;
		if (end > bytes.size())
		{
			return false;
		}

		outAtom.type = atomType;
		outAtom.payload = offset + headerSize;
		outAtom.end = static_cast<size_t>(end);
		return true;
	}

	static bool FindChildAtom(
		const std::vector<uint8_t>& bytes,
		size_t parentPayload,
		size_t parentEnd,
		uint32_t type,
		AtomRange& outAtom)
	{
		for (size_t cursor = parentPayload; cursor + 8 <= parentEnd; )
		{
			AtomRange atom = {};
			if (!ParseAtomHeader(bytes, cursor, atom) || atom.end > parentEnd)
			{
				return false;
			}

			if (atom.type == type)
			{
				outAtom = atom;
				return true;
			}

			cursor = atom.end;
		}

		return false;
	}

	static bool ParseSampleToChunkTable(
		const std::vector<uint8_t>& bytes,
		const AtomRange& atom,
		std::vector<QtmaSampleToChunkEntry>& outEntries)
	{
		uint32_t entryCount = 0;
		if (!ReadU32BE(bytes, atom.payload + 4, entryCount))
		{
			return false;
		}

		size_t cursor = atom.payload + 8;
		outEntries.clear();
		outEntries.reserve(entryCount);
		for (uint32_t i = 0; i < entryCount; i++)
		{
			uint32_t firstChunk = 0;
			uint32_t samplesPerChunk = 0;
			if (!ReadU32BE(bytes, cursor, firstChunk)
				|| !ReadU32BE(bytes, cursor + 4, samplesPerChunk))
			{
				return false;
			}

			if (firstChunk == 0 || samplesPerChunk == 0)
			{
				return false;
			}

			outEntries.push_back({ firstChunk - 1, samplesPerChunk });
			cursor += 12;
		}

		return true;
	}

	static bool ParseSampleSizeTable(
		const std::vector<uint8_t>& bytes,
		const AtomRange& atom,
		uint32_t& outSampleSize,
		std::vector<uint32_t>& outSampleSizes)
	{
		uint32_t sampleSize = 0;
		uint32_t sampleCount = 0;
		if (!ReadU32BE(bytes, atom.payload + 4, sampleSize)
			|| !ReadU32BE(bytes, atom.payload + 8, sampleCount))
		{
			return false;
		}

		outSampleSize = sampleSize;
		outSampleSizes.clear();

		if (sampleSize != 0)
		{
			return true;
		}

		size_t cursor = atom.payload + 12;
		outSampleSizes.reserve(sampleCount);
		for (uint32_t i = 0; i < sampleCount; i++)
		{
			uint32_t s = 0;
			if (!ReadU32BE(bytes, cursor, s))
			{
				return false;
			}

			outSampleSizes.push_back(s);
			cursor += 4;
		}

		return true;
	}

	static bool ParseChunkOffsets(
		const std::vector<uint8_t>& bytes,
		const AtomRange& atom,
		std::vector<uint64_t>& outOffsets)
	{
		uint32_t entryCount = 0;
		if (!ReadU32BE(bytes, atom.payload + 4, entryCount))
		{
			return false;
		}

		size_t cursor = atom.payload + 8;
		outOffsets.clear();
		outOffsets.reserve(entryCount);

		if (atom.type == 'co64')
		{
			for (uint32_t i = 0; i < entryCount; i++)
			{
				uint64_t offset = 0;
				if (!ReadU64BE(bytes, cursor, offset))
				{
					return false;
				}

				outOffsets.push_back(offset);
				cursor += 8;
			}
		}
		else
		{
			for (uint32_t i = 0; i < entryCount; i++)
			{
				uint32_t offset = 0;
				if (!ReadU32BE(bytes, cursor, offset))
				{
					return false;
				}

				outOffsets.push_back(offset);
				cursor += 4;
			}
		}

		return true;
	}

	static uint32_t GetSamplesPerChunk(
		const std::vector<QtmaSampleToChunkEntry>& table,
		size_t chunkIndex)
	{
		uint32_t samplesPerChunk = 0;
		for (const auto& entry : table)
		{
			if (chunkIndex < entry.firstChunk)
			{
				break;
			}
			samplesPerChunk = entry.samplesPerChunk;
		}
		return samplesPerChunk;
	}

	static bool ExtractQtmaTrackFromMovie(const std::vector<uint8_t>& bytes, QtmaTrack& outTrack)
	{
		AtomRange moov = {};
		bool foundMoov = false;
		for (size_t cursor = 0; cursor + 8 <= bytes.size(); )
		{
			AtomRange atom = {};
			if (!ParseAtomHeader(bytes, cursor, atom))
			{
				return false;
			}

			if (atom.type == 'moov')
			{
				moov = atom;
				foundMoov = true;
				break;
			}

			cursor = atom.end;
		}

		if (!foundMoov)
		{
			return false;
		}

		for (size_t trakCursor = moov.payload; trakCursor + 8 <= moov.end; )
		{
			AtomRange trakAtom = {};
			if (!ParseAtomHeader(bytes, trakCursor, trakAtom) || trakAtom.end > moov.end)
			{
				return false;
			}

			trakCursor = trakAtom.end;
			if (trakAtom.type != 'trak')
			{
				continue;
			}

			AtomRange mdiaAtom = {};
			if (!FindChildAtom(bytes, trakAtom.payload, trakAtom.end, 'mdia', mdiaAtom))
			{
				continue;
			}

			AtomRange mdhdAtom = {};
			AtomRange hdlrAtom = {};
			AtomRange minfAtom = {};
			if (!FindChildAtom(bytes, mdiaAtom.payload, mdiaAtom.end, 'mdhd', mdhdAtom)
				|| !FindChildAtom(bytes, mdiaAtom.payload, mdiaAtom.end, 'hdlr', hdlrAtom)
				|| !FindChildAtom(bytes, mdiaAtom.payload, mdiaAtom.end, 'minf', minfAtom))
			{
				continue;
			}

			uint32_t timeScale = 0;
			uint32_t componentType = 0;
			if (!ReadU32BE(bytes, mdhdAtom.payload + 12, timeScale)
				|| !ReadU32BE(bytes, hdlrAtom.payload + 8, componentType))
			{
				return false;
			}

			if (componentType != 'musi')
			{
				continue;
			}

			AtomRange stblAtom = {};
			if (!FindChildAtom(bytes, minfAtom.payload, minfAtom.end, 'stbl', stblAtom))
			{
				return false;
			}

			AtomRange stsdAtom = {};
			AtomRange stscAtom = {};
			AtomRange stszAtom = {};
			AtomRange stcoAtom = {};
			if (!FindChildAtom(bytes, stblAtom.payload, stblAtom.end, 'stsd', stsdAtom)
				|| !FindChildAtom(bytes, stblAtom.payload, stblAtom.end, 'stsc', stscAtom)
				|| !FindChildAtom(bytes, stblAtom.payload, stblAtom.end, 'stsz', stszAtom))
			{
				return false;
			}

			if (!FindChildAtom(bytes, stblAtom.payload, stblAtom.end, 'stco', stcoAtom))
			{
				if (!FindChildAtom(bytes, stblAtom.payload, stblAtom.end, 'co64', stcoAtom))
				{
					return false;
				}
			}

			uint32_t stsdEntryCount = 0;
			if (!ReadU32BE(bytes, stsdAtom.payload + 4, stsdEntryCount) || stsdEntryCount == 0)
			{
				return false;
			}

			std::vector<uint8_t> requestData;
			size_t stsdCursor = stsdAtom.payload + 8;
			for (uint32_t entryIndex = 0; entryIndex < stsdEntryCount; entryIndex++)
			{
				uint32_t entrySize = 0;
				uint32_t entryType = 0;
				if (!ReadU32BE(bytes, stsdCursor, entrySize)
					|| !ReadU32BE(bytes, stsdCursor + 4, entryType))
				{
					return false;
				}

				if (entrySize < 20 || stsdCursor + entrySize > stsdAtom.end)
				{
					return false;
				}

				if (entryType == 'musi')
				{
					const size_t requestOffset = stsdCursor + 20;
					const size_t requestSize = entrySize - 20;
					requestData.assign(bytes.begin() + requestOffset, bytes.begin() + requestOffset + requestSize);
					break;
				}

				stsdCursor += entrySize;
			}

			if (requestData.empty())
			{
				return false;
			}

			std::vector<QtmaSampleToChunkEntry> stscEntries;
			uint32_t fixedSampleSize = 0;
			std::vector<uint32_t> sampleSizes;
			std::vector<uint64_t> chunkOffsets;
			if (!ParseSampleToChunkTable(bytes, stscAtom, stscEntries)
				|| !ParseSampleSizeTable(bytes, stszAtom, fixedSampleSize, sampleSizes)
				|| !ParseChunkOffsets(bytes, stcoAtom, chunkOffsets))
			{
				return false;
			}

			outTrack.timeScale = timeScale == 0 ? 600 : timeScale;
			outTrack.bytes.clear();
			outTrack.bytes.reserve(requestData.size() + 8192);
			outTrack.bytes.insert(outTrack.bytes.end(), requestData.begin(), requestData.end());

			size_t currentSample = 0;
			for (size_t chunkIndex = 0; chunkIndex < chunkOffsets.size(); chunkIndex++)
			{
				const uint32_t samplesPerChunk = GetSamplesPerChunk(stscEntries, chunkIndex);
				if (samplesPerChunk == 0)
				{
					return false;
				}

				size_t chunkReadCursor = static_cast<size_t>(chunkOffsets[chunkIndex]);
				if (chunkReadCursor > bytes.size())
				{
					return false;
				}

				for (uint32_t sampleIndex = 0; sampleIndex < samplesPerChunk; sampleIndex++)
				{
					uint32_t sampleSize = fixedSampleSize;
					if (sampleSize == 0)
					{
						if (currentSample >= sampleSizes.size())
						{
							return false;
						}
						sampleSize = sampleSizes[currentSample++];
					}

					if (chunkReadCursor + sampleSize > bytes.size())
					{
						return false;
					}

					outTrack.bytes.insert(
						outTrack.bytes.end(),
						bytes.begin() + chunkReadCursor,
						bytes.begin() + chunkReadCursor + sampleSize);

					chunkReadCursor += sampleSize;
				}
			}

			return !outTrack.bytes.empty();
		}

		return false;
	}

	static QtmaWaveform WaveformForInstrument(uint32_t instrument)
	{
		if (instrument == 0x4001)
		{
			return QtmaWaveform::Noise;
		}

		const uint8_t gmProgram = static_cast<uint8_t>(instrument & 0x7F);
		const uint8_t family = gmProgram / 16;
		switch (family)
		{
			case 0: return QtmaWaveform::Triangle;
			case 1: return QtmaWaveform::Sine;
			case 2: return QtmaWaveform::Square;
			case 3: return QtmaWaveform::Saw;
			case 4: return QtmaWaveform::Square;
			case 5: return QtmaWaveform::Triangle;
			case 6: return QtmaWaveform::Saw;
			case 7: return QtmaWaveform::Sine;
			default: return QtmaWaveform::Sine;
		}
	}

	static bool ParseQtmaEvents(
		const QtmaTrack& track,
		std::vector<QtmaSynthNote>& outNotes,
		uint64_t& outEndTick)
	{
		if (track.timeScale == 0 || track.bytes.empty())
		{
			return false;
		}

		size_t cursor = 0;
		uint64_t currentTick = 0;
		std::unordered_map<uint32_t, QtmaPartState> partStates;
		outNotes.clear();
		outEndTick = 0;

		auto emitNote = [&](uint32_t part, uint8_t pitch, uint8_t velocity, uint32_t length)
		{
			if (velocity == 0 || length == 0)
			{
				return;
			}

			auto& state = partStates[part];
			const float velocityGain = static_cast<float>(velocity) / 127.0f;
			const float partGain = static_cast<float>(state.volume) / 127.0f;
			const float gain = velocityGain * partGain * 0.24f;		// Keep enough headroom before normalization.
			const float pan = DecodeQtmaPan(state.pan);
			const float leftGain = gain * std::sqrt(0.5f * (1.0f - pan));
			const float rightGain = gain * std::sqrt(0.5f * (1.0f + pan));

			QtmaSynthNote note = {};
			note.startTick = static_cast<uint32_t>(currentTick);
			note.lengthTicks = length;
			note.pitch = pitch;
			note.leftGain = leftGain;
			note.rightGain = rightGain;
			note.waveform = WaveformForInstrument(state.instrument);
			note.noiseSeed = static_cast<uint32_t>(
				(part * 2654435761u)
				^ (static_cast<uint32_t>(pitch) << 16)
				^ static_cast<uint32_t>(currentTick));
			outNotes.push_back(note);
			outEndTick = std::max(outEndTick, currentTick + length);
		};

		while (cursor + 4 <= track.bytes.size())
		{
			uint32_t control = 0;
			if (!ReadU32BE(track.bytes, cursor, control))
			{
				return false;
			}
			cursor += 4;

			switch (control >> 28)
			{
				case 0x0:
				case 0x1:
					currentTick += control & 0xFFFFFF;
					break;

				case 0x2:
				case 0x3:
					emitNote(
						(control >> 24) & 0x1F,
						static_cast<uint8_t>(((control >> 18) & 0x3F) + 32),
						static_cast<uint8_t>((control >> 11) & 0x7F),
						control & 0x7FF);
					break;

				case 0x4:
				case 0x5:
				{
					const uint32_t controller = (control >> 16) & 0xFF;
					const uint32_t part = (control >> 24) & 0x1F;
					auto& state = partStates[part];
					if (controller == 7)
					{
						state.volume = static_cast<uint8_t>((control >> 8) & 0xFF);
					}
					else if (controller == 10)
					{
						state.pan = static_cast<uint16_t>(control & 0xFFFF);
					}
					break;
				}

				case 0x6:
				case 0x7:
					// Marker events are editing metadata and don't affect playback synthesis.
					break;

				case 0x9:
				{
					uint32_t extra = 0;
					if (!ReadU32BE(track.bytes, cursor, extra))
					{
						return false;
					}
					cursor += 4;

					emitNote(
						(control >> 16) & 0xFFF,
						static_cast<uint8_t>((control >> 8) & 0xFF),
						static_cast<uint8_t>((extra >> 22) & 0x7F),
						extra & 0x3FFFFF);
					break;
				}

				case 0xA:
				{
					uint32_t extra = 0;
					if (!ReadU32BE(track.bytes, cursor, extra))
					{
						return false;
					}
					cursor += 4;

					const uint32_t controller = (extra >> 16) & 0x3FFF;
					const uint32_t part = (control >> 16) & 0xFFF;
					auto& state = partStates[part];
					if (controller == 7)
					{
						state.volume = static_cast<uint8_t>((extra >> 8) & 0xFF);
					}
					else if (controller == 10)
					{
						state.pan = static_cast<uint16_t>(extra & 0xFFFF);
					}
					break;
				}

				case 0x8:
				case 0xB:
				case 0xC:
				case 0xD:
				case 0xE:
					if (cursor + 4 > track.bytes.size())
					{
						return false;
					}
					cursor += 4;
					break;

				case 0xF:
				{
					const uint32_t part = (control >> 16) & 0xFFF;
					const uint32_t wordCount = control & 0xFFFF;
					if (wordCount < 2)
					{
						return false;
					}

					const size_t payloadSize = static_cast<size_t>(wordCount - 2) * 4;
					if (cursor + payloadSize + 4 > track.bytes.size())
					{
						return false;
					}

					uint16_t subtype = 0;
					if (!ReadU16BE(track.bytes, cursor + payloadSize, subtype))
					{
						return false;
					}
					subtype &= 0x3FFF;

					if (subtype == 1 && payloadSize >= 84)
					{
						uint32_t instrument = 0;
						if (!ReadU32BE(track.bytes, cursor + 80, instrument))
						{
							return false;
						}

						partStates[part].instrument = instrument;
					}

					cursor += payloadSize + 4;
					break;
				}

				default:
					break;
			}
		}

		return !outNotes.empty() && outEndTick > 0;
	}

	static inline float SampleWave(QtmaWaveform waveform, double phase, uint32_t noiseSeed, size_t sampleIndex)
	{
		switch (waveform)
		{
			case QtmaWaveform::Sine:
				return static_cast<float>(std::sin(phase));

			case QtmaWaveform::Triangle:
			{
				const float cycle = static_cast<float>(phase / kTwoPi);
				return 1.0f - 4.0f * std::fabs(cycle - std::floor(cycle + 0.5f));
			}

			case QtmaWaveform::Square:
				return phase < (kTwoPi * 0.5) ? 1.0f : -1.0f;

			case QtmaWaveform::Saw:
			{
				const float cycle = static_cast<float>(phase / kTwoPi);
				return 2.0f * (cycle - std::floor(cycle + 0.5f));
			}

			case QtmaWaveform::Noise:
			{
				uint32_t x = noiseSeed + static_cast<uint32_t>(sampleIndex * 2654435761u);
				x ^= x >> 16;
				x *= 0x7FEB352Du;
				x ^= x >> 15;
				x *= 0x846CA68Bu;
				x ^= x >> 16;
				return (static_cast<float>(x & 0xFFFFu) / 32767.5f) - 1.0f;
			}
		}

		return 0.0f;
	}

	static bool RenderSynthNotesToPCM(
		uint32_t timeScale,
		const std::vector<QtmaSynthNote>& notes,
		uint64_t endTick,
		std::vector<int16_t>& outPCM)
	{
		if (timeScale == 0 || notes.empty() || endTick == 0)
		{
			return false;
		}

		const int renderSampleRate = GetQtmaRenderSampleRate();

		const uint64_t totalSamples64 = std::max<uint64_t>(
			1,
			(endTick * renderSampleRate + timeScale - 1) / timeScale
				+ renderSampleRate / 4);

		if (totalSamples64 > std::numeric_limits<size_t>::max() / 2)
		{
			return false;
		}

		const size_t totalSamples = static_cast<size_t>(totalSamples64);
		std::vector<float> left(totalSamples, 0.0f);
		std::vector<float> right(totalSamples, 0.0f);

		for (const auto& note : notes)
		{
			const size_t startSample = static_cast<size_t>(
				(static_cast<uint64_t>(note.startTick) * renderSampleRate) / timeScale);
			size_t noteSamples = static_cast<size_t>(
				std::max<uint64_t>(
					1,
					(static_cast<uint64_t>(note.lengthTicks) * renderSampleRate) / timeScale));

			if (startSample >= totalSamples || noteSamples == 0)
			{
				continue;
			}

			size_t endSample = std::min(totalSamples, startSample + noteSamples);
			noteSamples = endSample - startSample;

			const double frequency = 440.0 * std::pow(2.0, (static_cast<int>(note.pitch) - 69) / 12.0);
			double phase = 0.0;
			const double phaseStep = (kTwoPi * frequency) / static_cast<double>(renderSampleRate);

			const size_t attackSamples = std::min(noteSamples, static_cast<size_t>(renderSampleRate / 160));
			const size_t releaseSamples = std::min(noteSamples, static_cast<size_t>(renderSampleRate / 24));

			for (size_t i = 0; i < noteSamples; i++)
			{
				float envelope = 1.0f;
				if (attackSamples > 0 && i < attackSamples)
				{
					envelope *= static_cast<float>(i) / static_cast<float>(attackSamples);
				}

				if (releaseSamples > 0 && noteSamples - i <= releaseSamples)
				{
					envelope *= static_cast<float>(noteSamples - i) / static_cast<float>(releaseSamples);
				}

				const float sample = SampleWave(note.waveform, phase, note.noiseSeed, i) * envelope;
				const size_t writeIndex = startSample + i;
				left[writeIndex] += sample * note.leftGain;
				right[writeIndex] += sample * note.rightGain;

				phase += phaseStep;
				if (phase >= kTwoPi)
				{
					phase -= kTwoPi;
				}
			}
		}

		float peak = 0.0f;
		float leftPeak = 0.0f;
		float rightPeak = 0.0f;
		for (size_t i = 0; i < totalSamples; i++)
		{
			leftPeak = std::max(leftPeak, std::fabs(left[i]));
			rightPeak = std::max(rightPeak, std::fabs(right[i]));
			peak = std::max(peak, leftPeak);
			peak = std::max(peak, rightPeak);
		}

		// Some legacy Oberin QuickTime music tracks currently synthesize as fully
		// one-sided output. When one channel is effectively silent, treat the render
		// as broken mono and mirror the audible side so music remains centered.
		if (leftPeak > 0.0001f && rightPeak <= 0.0001f)
		{
			right = left;
			rightPeak = leftPeak;
			peak = std::max(peak, rightPeak);
		}
		else if (rightPeak > 0.0001f && leftPeak <= 0.0001f)
		{
			left = right;
			leftPeak = rightPeak;
			peak = std::max(peak, leftPeak);
		}

		if (peak <= 0.0001f)
		{
			return false;
		}

		float scale = 0.95f / peak;
		scale = std::min(scale, 4.0f);

		outPCM.resize(totalSamples * 2);
		for (size_t i = 0; i < totalSamples; i++)
		{
			const float l = std::clamp(left[i] * scale, -1.0f, 1.0f);
			const float r = std::clamp(right[i] * scale, -1.0f, 1.0f);
			outPCM[i * 2] = static_cast<int16_t>(std::lrintf(l * 32767.0f));
			outPCM[i * 2 + 1] = static_cast<int16_t>(std::lrintf(r * 32767.0f));
		}

		return true;
	}

	static bool BuildTempoSegments(
		std::vector<MidiTempoChange> tempoChanges,
		uint16_t ticksPerQuarterNote,
		std::vector<MidiTempoSegment>& outSegments)
	{
		if (ticksPerQuarterNote == 0)
		{
			return false;
		}

		if (tempoChanges.empty())
		{
			tempoChanges.push_back({ 0, 500000 });
		}

		std::sort(tempoChanges.begin(), tempoChanges.end(), [](const MidiTempoChange& left, const MidiTempoChange& right) {
			if (left.tick != right.tick)
			{
				return left.tick < right.tick;
			}
			return left.microsecondsPerQuarter < right.microsecondsPerQuarter;
		});

		outSegments.clear();
		for (const MidiTempoChange& change : tempoChanges)
		{
			if (!outSegments.empty() && outSegments.back().tick == change.tick)
			{
				outSegments.back().microsecondsPerQuarter = change.microsecondsPerQuarter;
				continue;
			}

			outSegments.push_back({
				change.tick,
				change.microsecondsPerQuarter,
				0,
			});
		}

		if (outSegments.front().tick != 0)
		{
			outSegments.insert(outSegments.begin(), { 0, 500000, 0 });
		}

		for (size_t i = 1; i < outSegments.size(); i++)
		{
			const MidiTempoSegment& previous = outSegments[i - 1];
			MidiTempoSegment& current = outSegments[i];
			const uint64_t ticksDelta = current.tick - previous.tick;
			current.startMicroseconds = previous.startMicroseconds
				+ ((ticksDelta * previous.microsecondsPerQuarter) / ticksPerQuarterNote);
		}

		return true;
	}

	static uint64_t ConvertMidiTicksToMicroseconds(
		uint64_t tick,
		const std::vector<MidiTempoSegment>& tempoSegments,
		uint16_t ticksPerQuarterNote)
	{
		const MidiTempoSegment* activeSegment = &tempoSegments.front();
		for (const MidiTempoSegment& segment : tempoSegments)
		{
			if (segment.tick > tick)
			{
				break;
			}
			activeSegment = &segment;
		}

		const uint64_t deltaTicks = tick - activeSegment->tick;
		return activeSegment->startMicroseconds
			+ ((deltaTicks * activeSegment->microsecondsPerQuarter) / ticksPerQuarterNote);
	}

	static bool ParseStandardMidiTrack(
		const std::vector<uint8_t>& bytes,
		size_t trackPayload,
		size_t trackEnd,
		std::vector<QtmaSynthNote>& outNotes,
		std::vector<MidiTempoChange>& outTempoChanges,
		uint64_t& outTrackEndTick)
	{
		std::array<MidiChannelState, 16> channelStates = {};
		std::unordered_map<uint16_t, std::vector<PendingMidiNote>> activeNotes;
		size_t cursor = trackPayload;
		uint64_t currentTick = 0;
		uint8_t runningStatus = 0;

		auto closePendingNote = [&](uint8_t channel, uint8_t pitch, uint64_t noteEndTick)
		{
			const uint16_t key = static_cast<uint16_t>((static_cast<uint16_t>(channel) << 8) | pitch);
			auto activeNoteIterator = activeNotes.find(key);
			if (activeNoteIterator == activeNotes.end() || activeNoteIterator->second.empty())
			{
				return;
			}

			PendingMidiNote pending = activeNoteIterator->second.back();
			activeNoteIterator->second.pop_back();
			if (activeNoteIterator->second.empty())
			{
				activeNotes.erase(activeNoteIterator);
			}

			if (noteEndTick <= pending.startTick)
			{
				return;
			}

			QtmaSynthNote note = {};
			note.startTick = static_cast<uint32_t>(std::min<uint64_t>(pending.startTick, std::numeric_limits<uint32_t>::max()));
			note.lengthTicks = static_cast<uint32_t>(std::min<uint64_t>(noteEndTick - pending.startTick, std::numeric_limits<uint32_t>::max()));
			note.pitch = pending.pitch;
			note.leftGain = pending.leftGain;
			note.rightGain = pending.rightGain;
			note.waveform = pending.waveform;
			note.noiseSeed = pending.noiseSeed;
			outNotes.push_back(note);
		};

		while (cursor < trackEnd)
		{
			uint32_t deltaTicks = 0;
			if (!ReadVariableLengthQuantity(bytes, cursor, trackEnd, deltaTicks))
			{
				return false;
			}
			currentTick += deltaTicks;
			outTrackEndTick = std::max(outTrackEndTick, currentTick);

			if (cursor >= trackEnd)
			{
				break;
			}

			uint8_t status = bytes[cursor];
			if ((status & 0x80u) != 0)
			{
				cursor += 1;
				if (status < 0xF0u)
				{
					runningStatus = status;
				}
				else
				{
					runningStatus = 0;
				}
			}
			else
			{
				if (runningStatus == 0)
				{
					return false;
				}
				status = runningStatus;
			}

			if (status == 0xFFu)
			{
				if (cursor >= trackEnd)
				{
					return false;
				}

				const uint8_t metaType = bytes[cursor++];
				uint32_t payloadLength = 0;
				if (!ReadVariableLengthQuantity(bytes, cursor, trackEnd, payloadLength) || cursor + payloadLength > trackEnd)
				{
					return false;
				}

				if (metaType == 0x51u && payloadLength == 3)
				{
					const uint32_t tempo = (static_cast<uint32_t>(bytes[cursor]) << 16)
						| (static_cast<uint32_t>(bytes[cursor + 1]) << 8)
						| static_cast<uint32_t>(bytes[cursor + 2]);
					outTempoChanges.push_back({ currentTick, tempo });
				}
				else if (metaType == 0x2Fu)
				{
					cursor += payloadLength;
					break;
				}

				cursor += payloadLength;
				continue;
			}

			if (status == 0xF0u || status == 0xF7u)
			{
				uint32_t payloadLength = 0;
				if (!ReadVariableLengthQuantity(bytes, cursor, trackEnd, payloadLength) || cursor + payloadLength > trackEnd)
				{
					return false;
				}
				cursor += payloadLength;
				continue;
			}

			const uint8_t command = static_cast<uint8_t>(status >> 4);
			const uint8_t channel = static_cast<uint8_t>(status & 0x0Fu);
			if (cursor >= trackEnd)
			{
				return false;
			}

			auto readDataByte = [&](uint8_t& outByte) -> bool
			{
				if (cursor >= trackEnd)
				{
					return false;
				}
				outByte = bytes[cursor++];
				return (outByte & 0x80u) == 0;
			};

			uint8_t data1 = 0;
			uint8_t data2 = 0;
			if (!readDataByte(data1))
			{
				return false;
			}

			if (command != 0xCu && command != 0xDu)
			{
				if (!readDataByte(data2))
				{
					return false;
				}
			}

			MidiChannelState& channelState = channelStates[channel];
			switch (command)
			{
				case 0x8u:
					closePendingNote(channel, data1, currentTick);
					break;

				case 0x9u:
					if (data2 == 0)
					{
						closePendingNote(channel, data1, currentTick);
						break;
					}

					closePendingNote(channel, data1, currentTick);
					{
						const float velocityGain = static_cast<float>(data2) / 127.0f;
						const float partGain = static_cast<float>(channelState.volume) / 127.0f;
						const float gain = velocityGain * partGain * 0.24f;
						float leftGain = 0.0f;
						float rightGain = 0.0f;
						ComputeStereoGains(gain, DecodeMidiPan(channelState.pan), leftGain, rightGain);

						PendingMidiNote pending = {};
						pending.startTick = currentTick;
						pending.pitch = data1;
						pending.leftGain = leftGain;
						pending.rightGain = rightGain;
						pending.waveform = channel == 9
							? QtmaWaveform::Noise
							: WaveformForInstrument(channelState.program);
						pending.noiseSeed = static_cast<uint32_t>(
							(channel * 2654435761u)
							^ (static_cast<uint32_t>(data1) << 16)
							^ static_cast<uint32_t>(currentTick));

						const uint16_t key = static_cast<uint16_t>((static_cast<uint16_t>(channel) << 8) | data1);
						activeNotes[key].push_back(pending);
					}
					break;

				case 0xBu:
					if (data1 == 7)
					{
						channelState.volume = data2;
					}
					else if (data1 == 10)
					{
						channelState.pan = data2;
					}
					else if (data1 == 120 || data1 == 123)
					{
						std::vector<uint16_t> keysToClose;
						keysToClose.reserve(activeNotes.size());
						for (const auto& entry : activeNotes)
						{
							if ((entry.first >> 8) == channel)
							{
								keysToClose.push_back(entry.first);
							}
						}
						for (uint16_t key : keysToClose)
						{
							const uint8_t pitch = static_cast<uint8_t>(key & 0xFFu);
							while (activeNotes.find(key) != activeNotes.end())
							{
								closePendingNote(channel, pitch, currentTick);
							}
						}
					}
					break;

				case 0xCu:
					channelState.program = data1;
					break;

				default:
					break;
			}
		}

		std::vector<uint16_t> lingeringKeys;
		lingeringKeys.reserve(activeNotes.size());
		for (const auto& entry : activeNotes)
		{
			lingeringKeys.push_back(entry.first);
		}
		for (uint16_t key : lingeringKeys)
		{
			const uint8_t channel = static_cast<uint8_t>(key >> 8);
			const uint8_t pitch = static_cast<uint8_t>(key & 0xFFu);
			while (activeNotes.find(key) != activeNotes.end())
			{
				closePendingNote(channel, pitch, currentTick);
			}
		}

		return true;
	}

	static SndListHandle LoadStandardMidiAsResource(std::istream& stream)
	{
		std::vector<uint8_t> bytes;
		if (!ReadStreamBytesPreservingPosition(stream, bytes))
		{
			return nullptr;
		}

		uint32_t headerLength = 0;
		uint16_t format = 0;
		uint16_t trackCount = 0;
		uint16_t division = 0;
		if (bytes.size() < 14
			|| std::memcmp(bytes.data(), "MThd", 4) != 0
			|| !ReadU32BE(bytes, 4, headerLength)
			|| headerLength < 6
			|| !ReadU16BE(bytes, 8, format)
			|| !ReadU16BE(bytes, 10, trackCount)
			|| !ReadU16BE(bytes, 12, division))
		{
			return nullptr;
		}

		if ((division & 0x8000u) != 0 || trackCount == 0)
		{
			return nullptr;
		}

		size_t cursor = 8 + headerLength;
		std::vector<QtmaSynthNote> tickNotes;
		std::vector<MidiTempoChange> tempoChanges;
		tempoChanges.push_back({ 0, 500000 });
		uint64_t endTick = 0;

		for (uint16_t trackIndex = 0; trackIndex < trackCount; trackIndex++)
		{
			if (cursor + 8 > bytes.size() || std::memcmp(bytes.data() + cursor, "MTrk", 4) != 0)
			{
				return nullptr;
			}

			uint32_t trackLength = 0;
			if (!ReadU32BE(bytes, cursor + 4, trackLength))
			{
				return nullptr;
			}

			const size_t trackPayload = cursor + 8;
			const size_t trackEnd = trackPayload + trackLength;
			if (trackEnd > bytes.size())
			{
				return nullptr;
			}

			if (!ParseStandardMidiTrack(bytes, trackPayload, trackEnd, tickNotes, tempoChanges, endTick))
			{
				return nullptr;
			}

			cursor = trackEnd;
		}

		if (tickNotes.empty() || endTick == 0)
		{
			return nullptr;
		}

		std::vector<MidiTempoSegment> tempoSegments;
		if (!BuildTempoSegments(std::move(tempoChanges), division, tempoSegments))
		{
			return nullptr;
		}

		std::vector<QtmaSynthNote> notes;
		notes.reserve(tickNotes.size());
		uint64_t endMicroseconds = 0;
		for (const QtmaSynthNote& tickNote : tickNotes)
		{
			const uint64_t startMicroseconds = ConvertMidiTicksToMicroseconds(tickNote.startTick, tempoSegments, division);
			const uint64_t endNoteMicroseconds = ConvertMidiTicksToMicroseconds(
				static_cast<uint64_t>(tickNote.startTick) + static_cast<uint64_t>(tickNote.lengthTicks),
				tempoSegments,
				division);
			if (endNoteMicroseconds <= startMicroseconds)
			{
				continue;
			}

			if (startMicroseconds > std::numeric_limits<uint32_t>::max()
				|| (endNoteMicroseconds - startMicroseconds) > std::numeric_limits<uint32_t>::max())
			{
				return nullptr;
			}

			QtmaSynthNote note = tickNote;
			note.startTick = static_cast<uint32_t>(startMicroseconds);
			note.lengthTicks = static_cast<uint32_t>(endNoteMicroseconds - startMicroseconds);
			notes.push_back(note);
			endMicroseconds = std::max(endMicroseconds, endNoteMicroseconds);
		}

		if (notes.empty() || endMicroseconds == 0)
		{
			return nullptr;
		}

		std::sort(notes.begin(), notes.end(), [](const QtmaSynthNote& left, const QtmaSynthNote& right) {
			if (left.startTick != right.startTick)
			{
				return left.startTick < right.startTick;
			}
			return left.pitch < right.pitch;
		});

		std::vector<int16_t> pcm;
		if (!RenderSynthNotesToPCM(kMidiRenderTimeScale, notes, endMicroseconds, pcm))
		{
			return nullptr;
		}

		SampledSoundInfo info = {};
		info.nChannels = 2;
		info.nPackets = static_cast<uint32_t>(pcm.size() / 2);
		info.codecBitDepth = 16;
		info.sampleRate = GetQtmaRenderSampleRate();
		info.isCompressed = false;
#if __BIG_ENDIAN__
		info.bigEndian = true;
		info.compressionType = 'twos';
#else
		info.bigEndian = false;
		info.compressionType = 'sowt';
#endif
		info.dataStart = reinterpret_cast<char*>(pcm.data());
		info.compressedLength = static_cast<int>(pcm.size() * sizeof(int16_t));
		info.decompressedLength = info.compressedLength;
		info.baseNote = 60;
		info.loopStart = 0;
		info.loopEnd = 0;

		return info.MakeStandaloneResource();
	}

	static SndListHandle LoadQuickTimeMovieAsResource(std::istream& stream)
	{
		std::vector<uint8_t> bytes;
		if (!ReadStreamBytesPreservingPosition(stream, bytes))
		{
			return nullptr;
		}

		try
		{
			QtmaTrack track = {};
			if (!ExtractQtmaTrackFromMovie(bytes, track))
			{
				return nullptr;
			}

			std::vector<QtmaSynthNote> notes;
			uint64_t endTick = 0;
			if (!ParseQtmaEvents(track, notes, endTick))
			{
				return nullptr;
			}

			std::vector<int16_t> pcm;
			if (!RenderSynthNotesToPCM(track.timeScale, notes, endTick, pcm))
			{
				return nullptr;
			}

			SampledSoundInfo info = {};
			info.nChannels = 2;
			info.nPackets = static_cast<uint32_t>(pcm.size() / 2);
			info.codecBitDepth = 16;
			info.sampleRate = GetQtmaRenderSampleRate();
			info.isCompressed = false;
#if __BIG_ENDIAN__
			info.bigEndian = true;
			info.compressionType = 'twos';
#else
			info.bigEndian = false;
			info.compressionType = 'sowt';
#endif
			info.dataStart = reinterpret_cast<char*>(pcm.data());
			info.compressedLength = static_cast<int>(pcm.size() * sizeof(int16_t));
			info.decompressedLength = info.compressedLength;
			info.baseNote = 60;
			info.loopStart = 0;
			info.loopEnd = 0;

			return info.MakeStandaloneResource();
		}
		catch (const std::exception&)
		{
			return nullptr;
		}
	}
}

SndListHandle Pomme_SndLoadFileAsResource(short fRefNum)
{
	auto& spec = Pomme::Files::GetSpec(fRefNum);
	auto& stream = Pomme::Files::GetStream(fRefNum);

	u8string fileName((const char8_t*) spec.cName);
	fileName = UppercaseCopy(fileName);
	fs::path extension = fs::path(fileName).extension();

	// Guess media container from extension
	if (StreamLooksLikeStandardMidi(stream)
		|| extension == ".MID"
		|| extension == ".MIDI")
	{
		return LoadStandardMidiAsResource(stream);
	}
	else if (StreamLooksLikeAIFF(stream)
		|| extension == ".AIFF"
		|| extension == ".AIFC"
		|| extension == ".AIF")
	{
		return LoadAIFFAsResource(stream);
	}
	else if (StreamLooksLikeMP3(stream)
		|| extension == ".MP3")
	{
#ifndef POMME_NO_MP3
		return LoadMP3AsResource(stream);
#endif
	}

	return LoadQuickTimeMovieAsResource(stream);
}

//-----------------------------------------------------------------------------
// Extension: decompress

Boolean Pomme_DecompressSoundResource(SndListHandle* sndHandlePtr, long* offsetToHeader)
{
	SampledSoundInfo inInfo;
	GetSoundInfoFromSndResource((Handle) *sndHandlePtr, inInfo);

	if (!inInfo.dataStart)
	{
		throw std::runtime_error("cannot decompress snd resource without dataStart");
	}

	Handle h = NewHandleClear(2 + 4 + sizeof(SampledSoundInfo) + inInfo.decompressedLength);
	const char*		inDataStart		= inInfo.dataStart;
	char*			outDataStart	= *h+6+sizeof(SampledSoundInfo);

	SampledSoundInfo outInfo = inInfo;
	outInfo.dataStart			= nullptr;
	outInfo.isCompressed		= false;
	outInfo.compressedLength	= outInfo.decompressedLength;

	if (!inInfo.isCompressed)
	{
		// Raw PCM
		if (inInfo.decompressedLength != inInfo.compressedLength)
			throw std::runtime_error("decompressedLength != compressedLength???");

		memcpy(outDataStart, inDataStart, inInfo.decompressedLength);

		// If the PCM data's endianness doesn't match our native endianness, swap the bytes
		int bytesPerSample = inInfo.codecBitDepth / 8;
		if (inInfo.bigEndian != kIsBigEndianNative && bytesPerSample > 1)
		{
			int nIntegers = inInfo.decompressedLength / bytesPerSample;
			if (inInfo.decompressedLength != nIntegers * bytesPerSample)
				throw std::runtime_error("unexpected big-endian raw PCM decompressed length");

			ByteswapInts(bytesPerSample, nIntegers, outDataStart);
			outInfo.bigEndian = kIsBigEndianNative;
			if (bytesPerSample == 2)
			{
#if __BIG_ENDIAN__
				outInfo.compressionType = 'twos';
#else
				outInfo.compressionType = 'sowt';
#endif
			}
		}
	}
	else
	{
		auto codec   = Pomme::Sound::GetCodec(inInfo.compressionType);
		auto spanIn  = std::span(inDataStart, inInfo.compressedLength);
		auto spanOut = std::span(outDataStart, inInfo.decompressedLength);
		codec->Decode(inInfo.nChannels, spanIn, spanOut);

#if __BIG_ENDIAN__
		outInfo.compressionType		= 'twos';
		outInfo.bigEndian			= true;			// convert to native endianness
#else
		outInfo.compressionType		= 'sowt';
		outInfo.bigEndian			= false;		// convert to native endianness
#endif
		outInfo.codecBitDepth		= 16;
		outInfo.nPackets			= codec->SamplesPerPacket() * inInfo.nPackets;
	}

	// Write header
	memcpy(*h, "poPOMM", 6);
	memcpy(*h+6, &outInfo, sizeof(SampledSoundInfo));

	// Nuke compressed sound handle, replace it with the decopmressed one we've just created
	DisposeHandle((Handle) *sndHandlePtr);
	*sndHandlePtr = (SndListHandle) h;
	*offsetToHeader = 2;

	// Check offset
	long offsetCheck = 0;
	OSErr err = GetSoundHeaderOffset((SndListHandle) h, &offsetCheck);
	if (err != noErr || offsetCheck != 2)
	{
		throw std::runtime_error("Incorrect decompressed sound header offset");
	}

	return true;
}

//-----------------------------------------------------------------------------

std::unique_ptr<Pomme::Sound::Codec> Pomme::Sound::GetCodec(uint32_t fourCC)
{
	switch (fourCC)
	{
		case 0: // Assume MACE-3 by default.
		case 'MAC3':
			return std::make_unique<Pomme::Sound::MACE>();
		case 'ima4':
			return std::make_unique<Pomme::Sound::IMA4>();
		case 'alaw':
		case 'ulaw':
			return std::make_unique<Pomme::Sound::xlaw>(fourCC);
		default:
			throw std::runtime_error("Unknown audio codec: " + Pomme::FourCCString(fourCC));
	}
}
