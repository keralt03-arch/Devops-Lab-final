// Copyright Epic Games, Inc. All Rights Reserved.

#include "AscensionCloudSubsystem.h"
#include "Ascension.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/Guid.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UObject/UObjectIterator.h"

namespace
{
	UAscensionCloudSubsystem* FindActiveCloudSubsystem()
	{
		for (TObjectIterator<UGameInstance> It; It; ++It)
		{
			const UGameInstance* GI = *It;
			if (GI != nullptr && GI->GetWorld() != nullptr && GI->GetWorld()->IsGameWorld())
			{
				if (UAscensionCloudSubsystem* Sub = GI->GetSubsystem<UAscensionCloudSubsystem>())
				{
					return Sub;
				}
			}
		}
		return nullptr;
	}

	FAutoConsoleCommand CmdCloudStatus(
		TEXT("Ascension.CloudStatus"),
		TEXT("Prints current Kubernetes/Docker cloud telemetry connection and active live tuning."),
		FConsoleCommandDelegate::CreateLambda([]()
		{
			if (const UAscensionCloudSubsystem* Cloud = FindActiveCloudSubsystem())
			{
				const FString Msg = Cloud->GetDebugSummary();
				UE_LOG(LogAscension, Log, TEXT("%s"), *Msg);
				if (GEngine != nullptr)
				{
					GEngine->AddOnScreenDebugMessage(4101, 4.5f, Cloud->IsConnected() ? FColor::Cyan : FColor::Orange, Msg);
				}
			}
		}));

	FAutoConsoleCommand CmdSetCloudUrl(
		TEXT("Ascension.SetCloudUrl"),
		TEXT("Overrides the cloud backend URL at runtime (e.g. Ascension.SetCloudUrl http://127.0.0.1:30080)."),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			if (Args.Num() < 1)
			{
				return;
			}
			if (UAscensionCloudSubsystem* Cloud = FindActiveCloudSubsystem())
			{
				Cloud->SetCloudBaseUrl(Args[0]);
				if (GEngine != nullptr)
				{
					GEngine->AddOnScreenDebugMessage(4102, 3.5f, FColor::Cyan, FString::Printf(TEXT("Cloud URL set to %s"), *Cloud->BaseUrl));
				}
			}
		}));

	FAutoConsoleCommand CmdRefreshTuning(
		TEXT("Ascension.RefreshTuning"),
		TEXT("Immediately fetches live gameplay tuning from the cloud backend."),
		FConsoleCommandDelegate::CreateLambda([]()
		{
			if (UAscensionCloudSubsystem* Cloud = FindActiveCloudSubsystem())
			{
				Cloud->RefreshLiveTuning();
			}
		}));

	FAutoConsoleCommand CmdSendTestRun(
		TEXT("Ascension.SendTestRun"),
		TEXT("Sends a sample checkpoint event and speedrun telemetry payload to the cloud backend."),
		FConsoleCommandDelegate::CreateLambda([]()
		{
			if (UAscensionCloudSubsystem* Cloud = FindActiveCloudSubsystem())
			{
				Cloud->SendTestRunTelemetry();
			}
		}));
}

UAscensionCloudSubsystem* UAscensionCloudSubsystem::Get(const UObject* WorldContextObject)
{
	if (WorldContextObject == nullptr)
	{
		return nullptr;
	}
	const UWorld* World = WorldContextObject->GetWorld();
	if (World == nullptr)
	{
		return nullptr;
	}
	UGameInstance* GI = World->GetGameInstance();
	return GI != nullptr ? GI->GetSubsystem<UAscensionCloudSubsystem>() : nullptr;
}

void UAscensionCloudSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	BaseUrl = NormalizeBaseUrl(BaseUrl);
	ActiveTuning = FAscensionLiveTuning();
	CurrentRunId = FGuid::NewGuid().ToString(EGuidFormats::Short);
	RunStartPlatformSeconds = FPlatformTime::Seconds();
	LastPollPlatformSeconds = -100.0;
	DeathsInRun = 0;
	bRunSubmitted = false;
	bConnected = false;

	UE_LOG(LogAscension, Log, TEXT("AscensionCloudSubsystem initialized (BaseUrl=%s Enabled=%s)"),
		*BaseUrl, bTelemetryEnabled ? TEXT("true") : TEXT("false"));
}

void UAscensionCloudSubsystem::Deinitialize()
{
	Super::Deinitialize();
}

void UAscensionCloudSubsystem::Tick(float DeltaTime)
{
	const UGameInstance* GI = GetGameInstance();
	const UWorld* World = GI != nullptr ? GI->GetWorld() : nullptr;
	if (World == nullptr || !World->IsGameWorld())
	{
		return;
	}

	const double Now = FPlatformTime::Seconds();
	if ((Now - LastPollPlatformSeconds) >= static_cast<double>(FMath::Max(1.0f, BackgroundPollIntervalSeconds)))
	{
		LastPollPlatformSeconds = Now;
		RefreshLiveTuning();
	}
}

TStatId UAscensionCloudSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UAscensionCloudSubsystem, STATGROUP_Tickables);
}

FString UAscensionCloudSubsystem::NormalizeBaseUrl(const FString& RawUrl)
{
	FString Cleaned = RawUrl.TrimStartAndEnd();
	while (Cleaned.EndsWith(TEXT("/")))
	{
		Cleaned.LeftChopInline(1);
	}
	return Cleaned.IsEmpty() ? TEXT("http://127.0.0.1:30080") : Cleaned;
}

FString UAscensionCloudSubsystem::ExtractLastCause(const FString& Cause)
{
	return Cause.IsEmpty() ? TEXT("CombatOrFall") : Cause;
}

float UAscensionCloudSubsystem::GetElapsedRunSeconds() const
{
	return static_cast<float>(FMath::Max(0.0, FPlatformTime::Seconds() - RunStartPlatformSeconds));
}

void UAscensionCloudSubsystem::SetCloudBaseUrl(const FString& NewUrl)
{
	BaseUrl = NormalizeBaseUrl(NewUrl);
	RefreshLiveTuning();
}

void UAscensionCloudSubsystem::StartNewRun(bool bFetchLiveTuning)
{
	CurrentRunId = FGuid::NewGuid().ToString(EGuidFormats::Short);
	RunStartPlatformSeconds = FPlatformTime::Seconds();
	DeathsInRun = 0;
	bRunSubmitted = false;
	RecordedSplits.Reset();
	ReachedCheckpointSet.Reset();

	if (!bTelemetryEnabled)
	{
		return;
	}

	if (bFetchLiveTuning)
	{
		LastPollPlatformSeconds = FPlatformTime::Seconds();
		RefreshLiveTuning();
	}

	TSharedRef<FJsonObject> Payload = MakeShared<FJsonObject>();
	Payload->SetStringField(TEXT("run_id"), CurrentRunId);
	Payload->SetStringField(TEXT("player_name"), PlayerCallsign);
	Payload->SetStringField(TEXT("event_type"), TEXT("run_started"));
	Payload->SetStringField(TEXT("zone_or_checkpoint"), TEXT("Zone1_Spawn"));
	Payload->SetNumberField(TEXT("split_time_sec"), 0.0);
	PostJson(TEXT("/api/v1/events"), Payload, TEXT("run_started"));
}

void UAscensionCloudSubsystem::NotifyCheckpointReached(const FString& CheckpointName, float PlayerSpeedCmS)
{
	if (!bTelemetryEnabled)
	{
		return;
	}

	if (CurrentRunId.IsEmpty())
	{
		StartNewRun(false);
	}

	const float SplitSec = GetElapsedRunSeconds();
	if (!CheckpointName.IsEmpty())
	{
		RecordedSplits.Add(CheckpointName, SplitSec);
		ReachedCheckpointSet.Add(CheckpointName);
	}

	TSharedRef<FJsonObject> Payload = MakeShared<FJsonObject>();
	Payload->SetStringField(TEXT("run_id"), CurrentRunId);
	Payload->SetStringField(TEXT("player_name"), PlayerCallsign);
	Payload->SetStringField(TEXT("event_type"), TEXT("checkpoint_reached"));
	Payload->SetStringField(TEXT("zone_or_checkpoint"), CheckpointName);
	Payload->SetNumberField(TEXT("split_time_sec"), SplitSec);
	Payload->SetNumberField(TEXT("player_speed_cms"), FMath::Max(0.0f, PlayerSpeedCmS));
	PostJson(TEXT("/api/v1/events"), Payload, TEXT("checkpoint_reached"));
}

void UAscensionCloudSubsystem::NotifyPlayerDied(const FString& Cause)
{
	++DeathsInRun;
	if (!bTelemetryEnabled)
	{
		return;
	}

	TSharedRef<FJsonObject> Payload = MakeShared<FJsonObject>();
	Payload->SetStringField(TEXT("run_id"), CurrentRunId);
	Payload->SetStringField(TEXT("player_name"), PlayerCallsign);
	Payload->SetStringField(TEXT("event_type"), TEXT("player_died"));
	Payload->SetStringField(TEXT("cause"), ExtractLastCause(Cause));
	Payload->SetNumberField(TEXT("split_time_sec"), GetElapsedRunSeconds());
	PostJson(TEXT("/api/v1/events"), Payload, TEXT("player_died"));
}

void UAscensionCloudSubsystem::NotifyBossEncounterStarted()
{
	if (!bTelemetryEnabled)
	{
		return;
	}

	TSharedRef<FJsonObject> Payload = MakeShared<FJsonObject>();
	Payload->SetStringField(TEXT("run_id"), CurrentRunId);
	Payload->SetStringField(TEXT("player_name"), PlayerCallsign);
	Payload->SetStringField(TEXT("event_type"), TEXT("boss_started"));
	Payload->SetStringField(TEXT("zone_or_checkpoint"), TEXT("Zone5_BossArena"));
	Payload->SetNumberField(TEXT("split_time_sec"), GetElapsedRunSeconds());
	Payload->SetNumberField(TEXT("phase"), 1);
	PostJson(TEXT("/api/v1/events"), Payload, TEXT("boss_started"));
}

void UAscensionCloudSubsystem::NotifyBossPhaseChanged(int32 NewPhase, float RemainingHealth)
{
	if (!bTelemetryEnabled)
	{
		return;
	}

	TSharedRef<FJsonObject> Payload = MakeShared<FJsonObject>();
	Payload->SetStringField(TEXT("run_id"), CurrentRunId);
	Payload->SetStringField(TEXT("player_name"), PlayerCallsign);
	Payload->SetStringField(TEXT("event_type"), TEXT("boss_phase_changed"));
	Payload->SetStringField(TEXT("zone_or_checkpoint"), TEXT("Zone5_BossArena"));
	Payload->SetNumberField(TEXT("split_time_sec"), GetElapsedRunSeconds());
	Payload->SetNumberField(TEXT("phase"), NewPhase);
	Payload->SetNumberField(TEXT("boss_hp"), RemainingHealth);
	PostJson(TEXT("/api/v1/events"), Payload, TEXT("boss_phase_changed"));
}

void UAscensionCloudSubsystem::NotifyBossDefeated(const FString& BossName)
{
	if (!bTelemetryEnabled)
	{
		return;
	}

	const float TotalDuration = FMath::Max(0.1f, GetElapsedRunSeconds());

	TSharedRef<FJsonObject> EvtPayload = MakeShared<FJsonObject>();
	EvtPayload->SetStringField(TEXT("run_id"), CurrentRunId);
	EvtPayload->SetStringField(TEXT("player_name"), PlayerCallsign);
	EvtPayload->SetStringField(TEXT("event_type"), TEXT("boss_defeated"));
	EvtPayload->SetStringField(TEXT("zone_or_checkpoint"), BossName);
	EvtPayload->SetNumberField(TEXT("split_time_sec"), TotalDuration);
	EvtPayload->SetNumberField(TEXT("phase"), 2);
	EvtPayload->SetNumberField(TEXT("boss_hp"), 0.0);
	PostJson(TEXT("/api/v1/events"), EvtPayload, TEXT("boss_defeated"));

	if (bRunSubmitted)
	{
		return;
	}
	bRunSubmitted = true;

	TSharedRef<FJsonObject> SplitsObj = MakeShared<FJsonObject>();
	for (const TPair<FString, float>& Pair : RecordedSplits)
	{
		SplitsObj->SetNumberField(Pair.Key, Pair.Value);
	}

	TSharedRef<FJsonObject> RunPayload = MakeShared<FJsonObject>();
	RunPayload->SetStringField(TEXT("run_id"), CurrentRunId);
	RunPayload->SetStringField(TEXT("player_name"), PlayerCallsign);
	RunPayload->SetNumberField(TEXT("duration_sec"), TotalDuration);
	RunPayload->SetNumberField(TEXT("deaths"), DeathsInRun);
	RunPayload->SetNumberField(TEXT("checkpoints_reached"), ReachedCheckpointSet.Num());
	RunPayload->SetBoolField(TEXT("boss_defeated"), true);
	RunPayload->SetStringField(TEXT("preset_name"), ActiveTuning.PresetName);
	RunPayload->SetStringField(TEXT("client_version"), TEXT("UE5.8-Ascension"));
	RunPayload->SetObjectField(TEXT("splits"), SplitsObj);
	PostJson(TEXT("/api/v1/runs"), RunPayload, TEXT("submit_run"));
}

void UAscensionCloudSubsystem::SendTestRunTelemetry()
{
	const FString TestRunId = FString::Printf(TEXT("ue-test-%s"), *FGuid::NewGuid().ToString(EGuidFormats::Short));
	TSharedRef<FJsonObject> RunPayload = MakeShared<FJsonObject>();
	RunPayload->SetStringField(TEXT("run_id"), TestRunId);
	RunPayload->SetStringField(TEXT("player_name"), PlayerCallsign + TEXT("-UE"));
	RunPayload->SetNumberField(TEXT("duration_sec"), FMath::Max(12.5f, GetElapsedRunSeconds()));
	RunPayload->SetNumberField(TEXT("deaths"), DeathsInRun);
	RunPayload->SetNumberField(TEXT("checkpoints_reached"), FMath::Max(1, ReachedCheckpointSet.Num()));
	RunPayload->SetBoolField(TEXT("boss_defeated"), true);
	RunPayload->SetStringField(TEXT("preset_name"), ActiveTuning.PresetName);
	RunPayload->SetStringField(TEXT("client_version"), TEXT("UE5.8-ConsoleTest"));
	PostJson(TEXT("/api/v1/runs"), RunPayload, TEXT("console_test_run"));
}

void UAscensionCloudSubsystem::RefreshLiveTuning()
{
	if (!bTelemetryEnabled || BaseUrl.IsEmpty() || IsEngineExitRequested())
	{
		return;
	}

	FHttpModule& Http = FHttpModule::Get();
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = Http.CreateRequest();
	Request->SetURL(BaseUrl + TEXT("/api/v1/tuning"));
	Request->SetVerb(TEXT("GET"));
	Request->SetHeader(TEXT("Accept"), TEXT("application/json"));
	Request->SetTimeout(FMath::Clamp(RequestTimeoutSeconds, 0.3f, 10.0f));

	TWeakObjectPtr<UAscensionCloudSubsystem> WeakThis(this);
	Request->OnProcessRequestComplete().BindLambda(
		[WeakThis](FHttpRequestPtr, FHttpResponsePtr Response, bool bSucceeded)
		{
			UAscensionCloudSubsystem* Self = WeakThis.Get();
			if (Self == nullptr || !IsValid(Self))
			{
				return;
			}

			if (!bSucceeded || !Response.IsValid() || !EHttpResponseCodes::IsOk(Response->GetResponseCode()))
			{
				Self->bConnected = false;
				return;
			}

			TSharedPtr<FJsonObject> JsonObj;
			const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
			if (!FJsonSerializer::Deserialize(Reader, JsonObj) || !JsonObj.IsValid())
			{
				return;
			}

			FAscensionLiveTuning Parsed;
			JsonObj->TryGetStringField(TEXT("preset_name"), Parsed.PresetName);
			double Grav = 1.0, Spd = 1.0, BossHP = 1.0, BossCad = 1.0;
			if (JsonObj->TryGetNumberField(TEXT("gravity_multiplier"), Grav))
			{
				Parsed.GravityMultiplier = FMath::Clamp(static_cast<float>(Grav), 0.25f, 3.0f);
			}
			if (JsonObj->TryGetNumberField(TEXT("speed_multiplier"), Spd))
			{
				Parsed.SpeedMultiplier = FMath::Clamp(static_cast<float>(Spd), 0.5f, 2.5f);
			}
			if (JsonObj->TryGetNumberField(TEXT("boss_health_multiplier"), BossHP))
			{
				Parsed.BossHealthMultiplier = FMath::Clamp(static_cast<float>(BossHP), 0.25f, 4.0f);
			}
			if (JsonObj->TryGetNumberField(TEXT("boss_cadence_multiplier"), BossCad))
			{
				Parsed.BossCadenceMultiplier = FMath::Clamp(static_cast<float>(BossCad), 0.5f, 2.0f);
			}
			JsonObj->TryGetStringField(TEXT("server_message"), Parsed.ServerMessage);

			const bool bPresetChanged = (Self->ActiveTuning.PresetName != Parsed.PresetName) || !Self->bConnected;
			Self->ActiveTuning = Parsed;
			Self->bConnected = true;

			if (bPresetChanged)
			{
				UE_LOG(LogAscension, Log,
					TEXT("Cloud Live Tuning active: Preset=%s Grav=%.2fx Spd=%.2fx BossHP=%.2fx BossCad=%.2fx"),
					*Parsed.PresetName,
					Parsed.GravityMultiplier,
					Parsed.SpeedMultiplier,
					Parsed.BossHealthMultiplier,
					Parsed.BossCadenceMultiplier);
			}
		});

	Request->ProcessRequest();
}

void UAscensionCloudSubsystem::PostJson(const FString& Path, const TSharedRef<FJsonObject>& JsonBody, const FString& ActionLabel)
{
	if (!bTelemetryEnabled || BaseUrl.IsEmpty() || IsEngineExitRequested())
	{
		return;
	}

	FHttpModule& Http = FHttpModule::Get();
	FString SerializedBody;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&SerializedBody);
	if (!FJsonSerializer::Serialize(JsonBody, Writer))
	{
		return;
	}

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = Http.CreateRequest();
	Request->SetURL(BaseUrl + Path);
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetContentAsString(SerializedBody);
	Request->SetTimeout(FMath::Clamp(RequestTimeoutSeconds, 0.3f, 10.0f));

	TWeakObjectPtr<UAscensionCloudSubsystem> WeakThis(this);
	Request->OnProcessRequestComplete().BindLambda(
		[WeakThis, ActionLabel](FHttpRequestPtr, FHttpResponsePtr Response, bool bSucceeded)
		{
			UAscensionCloudSubsystem* Self = WeakThis.Get();
			if (Self == nullptr || !IsValid(Self))
			{
				return;
			}

			if (bSucceeded && Response.IsValid() && EHttpResponseCodes::IsOk(Response->GetResponseCode()))
			{
				Self->bConnected = true;
				++Self->EventsSent;
			}
			else
			{
				++Self->EventsFailed;
				UE_LOG(LogAscension, Verbose, TEXT("Cloud telemetry '%s' offline/failed (failures=%d)"), *ActionLabel, Self->EventsFailed);
			}
		});

	Request->ProcessRequest();
}

FString UAscensionCloudSubsystem::GetHUDStatusText() const
{
	if (!bTelemetryEnabled)
	{
		return TEXT("CLOUD: DISABLED");
	}
	if (!bConnected)
	{
		return TEXT("CLOUD: OFFLINE (LOCAL)");
	}
	return FString::Printf(TEXT("CLOUD: LIVE | %s (G:%.2fx S:%.2fx)"),
		*ActiveTuning.PresetName.ToUpper(),
		ActiveTuning.GravityMultiplier,
		ActiveTuning.SpeedMultiplier);
}

FString UAscensionCloudSubsystem::GetDebugSummary() const
{
	return FString::Printf(
		TEXT("Cloud[%s] URL=%s Connected=%s Preset=%s Grav=%.2fx Spd=%.2fx BossHP=%.2fx Sent=%d Failed=%d Run=%s (%.1fs)"),
		bTelemetryEnabled ? TEXT("ON") : TEXT("OFF"),
		*BaseUrl,
		bConnected ? TEXT("YES") : TEXT("NO"),
		*ActiveTuning.PresetName,
		ActiveTuning.GravityMultiplier,
		ActiveTuning.SpeedMultiplier,
		ActiveTuning.BossHealthMultiplier,
		EventsSent,
		EventsFailed,
		*CurrentRunId,
		GetElapsedRunSeconds());
}
