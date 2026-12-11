// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WProgressionSaveStore.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Crc.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

#if WITH_DEV_AUTOMATION_TESTS
bool FWProgressionSaveStore::bFailSavesForTests = false;
#endif

namespace
{
	constexpr uint32 Magic = 0x57505247;
	constexpr int32 EnvelopeVersion = 1;

	FString SaveSlot(const FString& Slot, int32 Bank)
	{
		return FString::Printf(TEXT("%s_%d"), *Slot, Bank);
	}

	UWProgressionSaveGame* Decode(TArray<uint8>& Bytes, bool& bUnsupported)
	{
		if (Bytes.Num() < 16)
			return nullptr;
		FMemoryReader Reader(Bytes);
		uint32 FileMagic = 0, CRC = 0;
		int32 Version = 0, Size = 0;
		Reader << FileMagic << Version << Size << CRC;
		if (FileMagic != Magic || Size < 0 || Size != Bytes.Num() - Reader.Tell() ||
			FCrc::MemCrc32(Bytes.GetData() + Reader.Tell(), Size) != CRC)
			return nullptr;
		if (Version != EnvelopeVersion)
		{
			bUnsupported = true;
			return nullptr;
		}
		TArray<uint8> Payload;
		Payload.Append(Bytes.GetData() + Reader.Tell(), Size);
		auto* Save = Cast<UWProgressionSaveGame>(UGameplayStatics::LoadGameFromMemory(Payload));
		if (Save && (Save->SchemaVersion < 1 || Save->SchemaVersion > 4))
			bUnsupported = true;
		return Save && (Save->SchemaVersion >= 1 && Save->SchemaVersion <= 4) && Save->Revision > 0 ? Save : nullptr;
	}
}

bool FWProgressionSaveStore::Load(const FString& Slot, FWProgressionState& State, int64& Revision, FString& Error)
{
	Revision = 0;
	State = FWProgressionState();
	bool bAnyFile = false, bUnsupported = false;
	for (int32 Bank = 0; Bank < 2; ++Bank)
	{
		const FString BankSlot = SaveSlot(Slot, Bank);
		if (!UGameplayStatics::DoesSaveGameExist(BankSlot, 0))
			continue;
		bAnyFile = true;
		TArray<uint8> Bytes;
		if (!UGameplayStatics::LoadDataFromSlot(Bytes, BankSlot, 0))
			continue;
		if (const auto* Save = Decode(Bytes, bUnsupported); Save && Save->Revision > Revision)
		{
			State = Save->State;
			Revision = Save->Revision;
		}
	}
	// 읽을 수 없는 기존 진행을 빈 상태로 덮어쓰지 않는다. 새 버전 저장은 별도 이관이 필요하다.
	if (bUnsupported || (bAnyFile && Revision == 0))
	{
		Error = bUnsupported ? TEXT("지원하지 않는 진행 저장 버전입니다. 이관이 필요합니다.") :
			TEXT("진행 저장 사본을 읽을 수 없습니다. 기존 저장은 보존했습니다.");
		return false;
	}
	return true;
}

bool FWProgressionSaveStore::Save(const FString& Slot, const FWProgressionState& State, int64 Revision, FString& Error)
{
#if WITH_DEV_AUTOMATION_TESTS
	if (bFailSavesForTests)
	{
		Error = TEXT("Injected progression save failure");
		return false;
	}
#endif
	auto* Save = NewObject<UWProgressionSaveGame>();
	Save->State = State;
	Save->Revision = Revision;
	TArray<uint8> Payload;
	if (Revision <= 0 || !UGameplayStatics::SaveGameToMemory(Save, Payload))
	{
		Error = TEXT("영구 진행을 직렬화하지 못했습니다.");
		return false;
	}
	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes);
	uint32 FileMagic = Magic, CRC = FCrc::MemCrc32(Payload.GetData(), Payload.Num());
	int32 Version = EnvelopeVersion, Size = Payload.Num();
	Writer << FileMagic << Version << Size << CRC;
	Writer.Serialize(Payload.GetData(), Size);
	const FString BankSlot = SaveSlot(Slot, static_cast<int32>(Revision % 2));
	TArray<uint8> ReadBack;
	bool bUnsupported = false;
	if (!UGameplayStatics::SaveDataToSlot(Bytes, BankSlot, 0) || !UGameplayStatics::LoadDataFromSlot(ReadBack, BankSlot, 0) ||
		ReadBack != Bytes || !Decode(ReadBack, bUnsupported))
	{
		// 실패한 새 사본을 재시작 때 확정 기록으로 읽지 않게 제거한다. 다른 정상 사본은 유지한다.
		UGameplayStatics::DeleteGameInSlot(BankSlot, 0);
		Error = TEXT("영구 진행 저장·재읽기 검증에 실패했습니다. 이전 진행은 유지됩니다.");
		return false;
	}
	return true;
}
