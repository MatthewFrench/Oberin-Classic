#include "test_helpers.h"
#include "test_timing.h"
#include "Pomme.h"
#include "PommeInit.h"
#include "PommeFiles.h"
#include "PommeSound.h"
#include <cmath>
#include <cstring>
#include <filesystem>

using namespace PommeTest;

TEST_CASE("QuickTime musi tracks load as sampled audio", "[integration][sound][quicktime][music]")
{
	START_TIMER("QuickTime musi tracks load as sampled audio");
	PommeTest::EnsurePommeInit();

	const std::filesystem::path musicDir = std::filesystem::path(OBERINGAME_DIR)
		/ "OberinGame"
		/ "assets"
		/ "Oberin Sounds";

	for (int track = 1; track <= 5; track++)
	{
		CAPTURE(track);
		const auto musicPath = (musicDir / ("music " + std::to_string(track))).string();
		REQUIRE(FileExists(musicPath));

		FSSpec spec = Pomme::Files::HostPathToFSSpec(musicPath);
		short fRefNum = -1;
		REQUIRE(FSpOpenDF(&spec, fsRdPerm, &fRefNum) == noErr);

		SndListHandle snd = Pomme_SndLoadFileAsResource(fRefNum);
		FSClose(fRefNum);
		REQUIRE(snd != nullptr);

		Pomme::Sound::SampledSoundInfo info = {};
		Pomme::Sound::GetSoundInfoFromSndResource((Handle) snd, info);

		REQUIRE(info.isCompressed == false);
		REQUIRE(info.codecBitDepth == 16);
		REQUIRE(info.nChannels == 2);
		REQUIRE(info.sampleRate > 0);
		REQUIRE(std::fabs(info.sampleRate - Pomme::Sound::GetMixerSampleRate()) <= 0.5);
		REQUIRE(info.nPackets > 0);
		REQUIRE(info.compressedLength > 0);
		REQUIRE(info.decompressedLength == info.compressedLength);

		DisposeHandle((Handle) snd);
	}
}

TEST_CASE("Sound resource decompression normalizes little-endian metadata", "[integration][sound][decompress]")
{
	START_TIMER("Sound resource decompression normalizes little-endian metadata");
	PommeTest::EnsurePommeInit();

	const std::filesystem::path soundsPath = std::filesystem::path(OBERINGAME_DIR)
		/ "OberinGame"
		/ "assets"
		/ "Oberin Sounds"
		/ "Sounds.sds";

	REQUIRE(FileExists(soundsPath.string()));

	FSSpec spec = Pomme::Files::HostPathToFSSpec(soundsPath.string());
	short refNum = FSpOpenResFile(&spec, fsRdPerm);
	REQUIRE(refNum > 0);
	UseResFile(refNum);

	REQUIRE(Count1Resources('snd ') > 0);
	Handle sourceHandle = nullptr;
	const short soundCount = Count1Resources('snd ');
	for (short index = 1; index <= soundCount; ++index)
	{
		Handle candidateHandle = Get1IndResource('snd ', index);
		if (candidateHandle == nullptr || *candidateHandle == nullptr)
		{
			continue;
		}

		Pomme::Sound::SampledSoundInfo candidateInfo = {};
		Pomme::Sound::GetSoundInfoFromSndResource(candidateHandle, candidateInfo);
		const bool needsNormalization =
			candidateInfo.isCompressed
			|| (candidateInfo.codecBitDepth > 8 && candidateInfo.bigEndian != kIsBigEndianNative);

		if (needsNormalization)
		{
			sourceHandle = candidateHandle;
			break;
		}
	}

	REQUIRE(sourceHandle != nullptr);
	REQUIRE(*sourceHandle != nullptr);

	Handle clonedHandle = nullptr;
	REQUIRE(PtrToHand(*sourceHandle, &clonedHandle, GetHandleSize(sourceHandle)) == noErr);
	REQUIRE(clonedHandle != nullptr);

	long offsetToHeader = 0;
	REQUIRE(Pomme_DecompressSoundResource(reinterpret_cast<SndListHandle*>(&clonedHandle), &offsetToHeader));

	Pomme::Sound::SampledSoundInfo info = {};
	Pomme::Sound::GetSoundInfoFromSndResource(clonedHandle, info);

	REQUIRE(info.isCompressed == false);
	REQUIRE(info.codecBitDepth >= 8);
#if __BIG_ENDIAN__
	REQUIRE(info.compressionType == 'twos');
#else
	REQUIRE(info.compressionType == 'sowt');
#endif

	DisposeHandle(clonedHandle);
	CloseResFile(refNum);
}

TEST_CASE("QuickTime music tracks keep audible energy in both channels", "[integration][sound][quicktime][music][stereo]")
{
	START_TIMER("QuickTime music tracks keep audible energy in both channels");
	PommeTest::EnsurePommeInit();

	const std::filesystem::path musicDir = std::filesystem::path(OBERINGAME_DIR)
		/ "OberinGame"
		/ "assets"
		/ "Oberin Sounds";

	for (int track = 1; track <= 5; track++)
	{
		CAPTURE(track);
		const auto musicPath = (musicDir / ("music " + std::to_string(track))).string();
		REQUIRE(FileExists(musicPath));

		FSSpec spec = Pomme::Files::HostPathToFSSpec(musicPath);
		short fRefNum = -1;
		REQUIRE(FSpOpenDF(&spec, fsRdPerm, &fRefNum) == noErr);

		SndListHandle snd = Pomme_SndLoadFileAsResource(fRefNum);
		FSClose(fRefNum);
		REQUIRE(snd != nullptr);

		Pomme::Sound::SampledSoundInfo info = {};
		Pomme::Sound::GetSoundInfoFromSndResource((Handle) snd, info);

		REQUIRE(info.nChannels == 2);
		REQUIRE(info.codecBitDepth == 16);
		REQUIRE(info.dataStart != nullptr);
		REQUIRE(info.decompressedLength >= 4);

		const auto sampleCount = static_cast<size_t>(info.decompressedLength / sizeof(int16_t));
		REQUIRE((sampleCount % 2) == 0);

		double leftEnergy = 0.0;
		double rightEnergy = 0.0;
		for (size_t i = 0; i < sampleCount; i += 2)
		{
			int16_t leftSample = 0;
			int16_t rightSample = 0;
			std::memcpy(&leftSample, info.dataStart + (i * sizeof(int16_t)), sizeof(leftSample));
			std::memcpy(&rightSample, info.dataStart + ((i + 1) * sizeof(int16_t)), sizeof(rightSample));

			if (info.bigEndian)
			{
				leftSample = static_cast<int16_t>(
					(static_cast<uint16_t>(leftSample) >> 8)
					| (static_cast<uint16_t>(leftSample) << 8));
				rightSample = static_cast<int16_t>(
					(static_cast<uint16_t>(rightSample) >> 8)
					| (static_cast<uint16_t>(rightSample) << 8));
			}

			leftEnergy += std::abs(static_cast<int>(leftSample));
			rightEnergy += std::abs(static_cast<int>(rightSample));
		}

		INFO("leftEnergy=" << leftEnergy << " rightEnergy=" << rightEnergy);
		REQUIRE(leftEnergy > 0.0);
		REQUIRE(rightEnergy > 0.0);
		REQUIRE((rightEnergy / leftEnergy) > 0.10);
		REQUIRE((leftEnergy / rightEnergy) > 0.10);

		DisposeHandle((Handle) snd);
	}
}

TEST_CASE("Standard MIDI music track loads as sampled audio", "[integration][sound][midi][music]")
{
	START_TIMER("Standard MIDI music track loads as sampled audio");
	PommeTest::EnsurePommeInit();

	const std::filesystem::path musicPath = std::filesystem::path(OBERINGAME_DIR)
		/ "OberinGame"
		/ "assets"
		/ "Oberin Sounds"
		/ "music 6";

	REQUIRE(FileExists(musicPath.string()));

	FSSpec spec = Pomme::Files::HostPathToFSSpec(musicPath.string());
	short fRefNum = -1;
	REQUIRE(FSpOpenDF(&spec, fsRdPerm, &fRefNum) == noErr);

	SndListHandle snd = Pomme_SndLoadFileAsResource(fRefNum);
	FSClose(fRefNum);
	REQUIRE(snd != nullptr);

	Pomme::Sound::SampledSoundInfo info = {};
	Pomme::Sound::GetSoundInfoFromSndResource((Handle) snd, info);

	REQUIRE(info.isCompressed == false);
	REQUIRE(info.codecBitDepth == 16);
	REQUIRE(info.nChannels == 2);
	REQUIRE(info.sampleRate > 0);
	REQUIRE(std::fabs(info.sampleRate - Pomme::Sound::GetMixerSampleRate()) <= 0.5);
	REQUIRE(info.nPackets > 0);
	REQUIRE(info.compressedLength > 0);
	REQUIRE(info.decompressedLength == info.compressedLength);
	REQUIRE(info.dataStart != nullptr);

	const auto sampleCount = static_cast<size_t>(info.decompressedLength / sizeof(int16_t));
	REQUIRE((sampleCount % 2) == 0);

	double leftEnergy = 0.0;
	double rightEnergy = 0.0;
	for (size_t i = 0; i < sampleCount; i += 2)
	{
		int16_t leftSample = 0;
		int16_t rightSample = 0;
		std::memcpy(&leftSample, info.dataStart + (i * sizeof(int16_t)), sizeof(leftSample));
		std::memcpy(&rightSample, info.dataStart + ((i + 1) * sizeof(int16_t)), sizeof(rightSample));

		if (info.bigEndian)
		{
			leftSample = static_cast<int16_t>(
				(static_cast<uint16_t>(leftSample) >> 8)
				| (static_cast<uint16_t>(leftSample) << 8));
			rightSample = static_cast<int16_t>(
				(static_cast<uint16_t>(rightSample) >> 8)
				| (static_cast<uint16_t>(rightSample) << 8));
		}

		leftEnergy += std::abs(static_cast<int>(leftSample));
		rightEnergy += std::abs(static_cast<int>(rightSample));
	}

	INFO("leftEnergy=" << leftEnergy << " rightEnergy=" << rightEnergy);
	REQUIRE(leftEnergy > 0.0);
	REQUIRE(rightEnergy > 0.0);

	DisposeHandle((Handle) snd);
}
