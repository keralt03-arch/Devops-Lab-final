// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "AscensionCloudSubsystem.generated.h"

class IHttpRequest;
class IHttpResponse;
class FJsonObject;

USTRUCT(BlueprintType)
struct ASCENSION_API FAscensionLiveTuning
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Cloud|Tuning")
	FString PresetName = TEXT("standard");

	UPROPERTY(BlueprintReadOnly, Category="Cloud|Tuning")
	float GravityMultiplier = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category="Cloud|Tuning")
	float SpeedMultiplier = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category="Cloud|Tuning")
	float BossHealthMultiplier = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category="Cloud|Tuning")
	float BossCadenceMultiplier = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category="Cloud|Tuning")
	FString ServerMessage = TEXT("LOCAL DEMO MODE");
};

/**
 * Fault-tolerant HTTP/JSON telemetry & Kubernetes live-tuning client for Ascension.
 * Streams checkpoint splits, deaths, boss transitions, and completed speedruns asynchronously
 * while polling live cloud physics/difficulty multipliers without blocking the game thread.
 */
UCLASS(Config=Game, DefaultConfig)
class ASCENSION_API UAscensionCloudSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	static UAscensionCloudSubsystem* Get(const UObject* WorldContextObject);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return !IsTemplate() && bTelemetryEnabled; }
	virtual bool IsTickableWhenPaused() const override { return false; }

	UFUNCTION(BlueprintCallable, Category="Cloud|Telemetry")
	void StartNewRun(bool bFetchLiveTuning = true);

	UFUNCTION(BlueprintCallable, Category="Cloud|Telemetry")
	void NotifyCheckpointReached(const FString& CheckpointName, float PlayerSpeedCmS);

	UFUNCTION(BlueprintCallable, Category="Cloud|Telemetry")
	void NotifyPlayerDied(const FString& Cause = TEXT("Hazard"));

	UFUNCTION(BlueprintCallable, Category="Cloud|Telemetry")
	void NotifyBossEncounterStarted();

	UFUNCTION(BlueprintCallable, Category="Cloud|Telemetry")
	void NotifyBossPhaseChanged(int32 NewPhase, float RemainingHealth);

	UFUNCTION(BlueprintCallable, Category="Cloud|Telemetry")
	void NotifyBossDefeated(const FString& BossName);

	UFUNCTION(BlueprintCallable, Category="Cloud|Tuning")
	void RefreshLiveTuning();

	UFUNCTION(BlueprintCallable, Category="Cloud|Telemetry")
	void SendTestRunTelemetry();

	UFUNCTION(BlueprintCallable, Category="Cloud|Config")
	void SetCloudBaseUrl(const FString& NewUrl);

	UFUNCTION(BlueprintPure, Category="Cloud|Tuning")
	const FAscensionLiveTuning& GetLiveTuning() const { return ActiveTuning; }

	UFUNCTION(BlueprintPure, Category="Cloud|Status")
	bool IsConnected() const { return bConnected; }

	UFUNCTION(BlueprintPure, Category="Cloud|Status")
	bool IsTelemetryEnabled() const { return bTelemetryEnabled; }

	UFUNCTION(BlueprintPure, Category="Cloud|Status")
	float GetElapsedRunSeconds() const;

	UFUNCTION(BlueprintPure, Category="Cloud|Status")
	FString GetHUDStatusText() const;

	UFUNCTION(BlueprintPure, Category="Cloud|Status")
	FString GetDebugSummary() const;

	UPROPERTY(Config, EditAnywhere, BlueprintReadWrite, Category="Cloud|Config")
	FString BaseUrl = TEXT("http://127.0.0.1:30080");

	UPROPERTY(Config, EditAnywhere, BlueprintReadWrite, Category="Cloud|Config")
	FString PlayerCallsign = TEXT("Runner");

	UPROPERTY(Config, EditAnywhere, BlueprintReadWrite, Category="Cloud|Config")
	bool bTelemetryEnabled = true;

	UPROPERTY(Config, EditAnywhere, BlueprintReadWrite, Category="Cloud|Config", meta=(ClampMin="0.3", ClampMax="10.0"))
	float RequestTimeoutSeconds = 2.0f;

	UPROPERTY(Config, EditAnywhere, BlueprintReadWrite, Category="Cloud|Config", meta=(ClampMin="1.0", ClampMax="60.0"))
	float BackgroundPollIntervalSeconds = 6.0f;

private:
	void PostJson(const FString& Path, const TSharedRef<FJsonObject>& JsonBody, const FString& ActionLabel);
	static FString NormalizeBaseUrl(const FString& RawUrl);
	static FString ExtractLastCause(const FString& Cause);

	FAscensionLiveTuning ActiveTuning;
	FString CurrentRunId;
	TMap<FString, float> RecordedSplits;
	TSet<FString> ReachedCheckpointSet;
	double RunStartPlatformSeconds = 0.0;
	double LastPollPlatformSeconds = -100.0;
	int32 DeathsInRun = 0;
	bool bRunSubmitted = false;
	bool bConnected = false;
	int32 EventsSent = 0;
	int32 EventsFailed = 0;
};
