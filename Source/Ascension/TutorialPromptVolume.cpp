// Copyright Epic Games, Inc. All Rights Reserved.

#include "TutorialPromptVolume.h"
#include "AscensionCharacter.h"
#include "AscensionHUD.h"
#include "Components/BoxComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

ATutorialPromptVolume::ATutorialPromptVolume()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	TriggerBox = CreateDefaultSubobject<UBoxComponent>(TEXT("TriggerBox"));
	TriggerBox->SetupAttachment(SceneRoot);
	TriggerBox->SetBoxExtent(FVector(380.0f, 420.0f, 240.0f));
	TriggerBox->SetCollisionObjectType(ECC_WorldStatic);
	TriggerBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	TriggerBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	TriggerBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	TriggerBox->SetGenerateOverlapEvents(true);
	TriggerBox->CanCharacterStepUpOn = ECB_No;
	TriggerBox->SetHiddenInGame(true);
}

void ATutorialPromptVolume::BeginPlay()
{
	Super::BeginPlay();

	if (TriggerBox != nullptr)
	{
		TriggerBox->OnComponentBeginOverlap.AddUniqueDynamic(this, &ATutorialPromptVolume::HandleBeginOverlap);
		TriggerBox->OnComponentEndOverlap.AddUniqueDynamic(this, &ATutorialPromptVolume::HandleEndOverlap);
	}
}

void ATutorialPromptVolume::HandleBeginOverlap(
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

	const AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(OtherActor);
	if (PlayerChar == nullptr || PlayerChar->IsDead())
	{
		return;
	}

	bHasTriggered = true;

	if (const APlayerController* PC = Cast<APlayerController>(PlayerChar->GetController()))
	{
		if (AAscensionHUD* HUD = Cast<AAscensionHUD>(PC->GetHUD()))
		{
			if (!ActionTitle.IsEmpty())
			{
				HUD->ShowTutorialPrompt(TutorialId, KeycapText, ActionTitle, SubText, AutoDismissDuration);
			}
			if (!ZoneToastText.IsEmpty() && !bZoneToastShown)
			{
				bZoneToastShown = true;
				HUD->ShowCheckpointNotification(ZoneToastText, 2.8f);
			}
		}
	}

	if (PromptPingSFX != nullptr)
	{
		UGameplayStatics::PlaySound2D(this, PromptPingSFX.Get(), 0.42f, 1.05f);
	}
}

void ATutorialPromptVolume::HandleEndOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex)
{
	if (!bDismissOnExit || OtherActor == nullptr)
	{
		return;
	}

	const AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(OtherActor);
	if (PlayerChar == nullptr)
	{
		return;
	}

	if (const APlayerController* PC = Cast<APlayerController>(PlayerChar->GetController()))
	{
		if (AAscensionHUD* HUD = Cast<AAscensionHUD>(PC->GetHUD()))
		{
			if (HUD->DismissTutorialPrompt(TutorialId) && PromptCompleteSFX != nullptr)
			{
				UGameplayStatics::PlaySound2D(this, PromptCompleteSFX.Get(), 0.36f, 1.15f);
			}
		}
	}
}
