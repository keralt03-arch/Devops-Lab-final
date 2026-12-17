// Copyright Epic Games, Inc. All Rights Reserved.

#include "CheckpointTriggerVolume.h"
#include "Ascension.h"
#include "AscensionBossBase.h"
#include "AscensionCharacter.h"
#include "AscensionCloudSubsystem.h"
#include "AscensionHUD.h"
#include "Components/ArrowComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

ACheckpointTriggerVolume::ACheckpointTriggerVolume()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	TriggerBox = CreateDefaultSubobject<UBoxComponent>(TEXT("TriggerBox"));
	TriggerBox->SetupAttachment(SceneRoot);
	TriggerBox->SetBoxExtent(FVector(220.0f, 320.0f, 180.0f));
	TriggerBox->SetCollisionObjectType(ECC_WorldStatic);
	TriggerBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	TriggerBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	TriggerBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	TriggerBox->SetGenerateOverlapEvents(true);
	TriggerBox->CanCharacterStepUpOn = ECB_No;
	TriggerBox->SetHiddenInGame(true);

	RespawnPoint = CreateDefaultSubobject<USceneComponent>(TEXT("RespawnPoint"));
	RespawnPoint->SetupAttachment(SceneRoot);
	RespawnPoint->SetRelativeLocation(FVector(-120.0f, 0.0f, 0.0f));

	RespawnDirectionArrow = CreateDefaultSubobject<UArrowComponent>(TEXT("RespawnDirectionArrow"));
	RespawnDirectionArrow->SetupAttachment(RespawnPoint);
	RespawnDirectionArrow->ArrowColor = FColor(40, 230, 190);
	RespawnDirectionArrow->ArrowSize = 1.6f;
	RespawnDirectionArrow->bIsScreenSizeScaled = false;
	RespawnDirectionArrow->SetHiddenInGame(true);
}

void ACheckpointTriggerVolume::BeginPlay()
{
	Super::BeginPlay();

	if (TriggerBox != nullptr)
	{
		TriggerBox->OnComponentBeginOverlap.AddUniqueDynamic(this, &ACheckpointTriggerVolume::HandleTriggerBeginOverlap);
	}
}

void ACheckpointTriggerVolume::HandleTriggerBeginOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if ((bTriggerOnce && bHasTriggered) || OtherActor == nullptr || OtherActor == this)
	{
		return;
	}

	AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(OtherActor);
	if (PlayerChar == nullptr || PlayerChar->IsDead())
	{
		return;
	}

	const UWorld* World = GetWorld();
	const double Now = World != nullptr ? World->GetTimeSeconds() : 0.0;
	if (World != nullptr && (Now - LastTriggerTime) < 0.5)
	{
		return;
	}
	LastTriggerTime = Now;

	if (bRespawnOnOverlap)
	{
		UE_LOG(LogAscension, Log, TEXT("Pit hazard %s respawning %s at checkpoint"), *GetName(), *PlayerChar->GetName());
		if (UAscensionCloudSubsystem* Cloud = UAscensionCloudSubsystem::Get(this))
		{
			Cloud->NotifyPlayerDied(GetActorLabel());
		}
		PlayerChar->RespawnAtCheckpoint();
		return;
	}

	const FTransform CheckpointXform = RespawnPoint != nullptr ? RespawnPoint->GetComponentTransform() : GetActorTransform();
	PlayerChar->SetCheckpointTransform(CheckpointXform);
	bHasTriggered = true;

	UE_LOG(LogAscension, Log, TEXT("Checkpoint %s activated for %s at %s"),
		*GetName(), *PlayerChar->GetName(), *CheckpointXform.GetLocation().ToCompactString());

	if (UAscensionCloudSubsystem* Cloud = UAscensionCloudSubsystem::Get(this))
	{
		Cloud->NotifyCheckpointReached(GetActorLabel(), PlayerChar->GetCurrentSpeed2D());
	}

	if (bShowHUDConfirmation && !CheckpointConfirmationText.IsEmpty())
	{
		if (const APlayerController* PC = Cast<APlayerController>(PlayerChar->GetController()))
		{
			if (AAscensionHUD* HUD = Cast<AAscensionHUD>(PC->GetHUD()))
			{
				HUD->ShowCheckpointNotification(CheckpointConfirmationText);
			}
		}
	}

	if (bTriggerBossEncounter && BossToActivate != nullptr)
	{
		BossToActivate->StartBossEncounter();
	}
}
