// Copyright Epic Games, Inc. All Rights Reserved.

#include "AscensionHUD.h"
#include "AscensionCharacter.h"
#include "AscensionCloudSubsystem.h"
#include "ParkourMovementComponent.h"
#include "WeaponBase.h"
#include "WeaponSwapComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AAscensionHUD::AAscensionHUD()
{
	static ConstructorHelpers::FObjectFinder<USoundBase> NormalHitFinder(TEXT("/Engine/VREditor/Sounds/VR_click2_Cue.VR_click2_Cue"));
	if (NormalHitFinder.Succeeded())
	{
		NormalHitSFX = NormalHitFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> CritHitFinder(TEXT("/Engine/VREditor/Sounds/VR_confirm_Cue.VR_confirm_Cue"));
	if (CritHitFinder.Succeeded())
	{
		WeakPointCritSFX = CritHitFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> ArmorDeflectFinder(TEXT("/Engine/VREditor/Sounds/VR_negative_Cue.VR_negative_Cue"));
	if (ArmorDeflectFinder.Succeeded())
	{
		ArmorDeflectSFX = ArmorDeflectFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> KillConfirmFinder(TEXT("/Engine/VREditor/Sounds/UI/Object_Snaps_To_Another_Actor.Object_Snaps_To_Another_Actor"));
	if (KillConfirmFinder.Succeeded())
	{
		KillConfirmSFX = KillConfirmFinder.Object;
	}
}

void AAscensionHUD::TriggerHitmarker(ECombatHitResult HitResult, bool bWasKill)
{
	if (GetWorld() == nullptr)
	{
		return;
	}

	LastHitResult = HitResult;
	bLastHitWasKill = bWasKill;
	HitmarkerStartTime = GetWorld()->GetRealTimeSeconds();
	HitmarkerDuration = bWasKill ? 0.28f : 0.18f;

	if (HitResult == ECombatHitResult::WeakPointCrit && WeakPointCritSFX != nullptr)
	{
		UGameplayStatics::PlaySound2D(this, WeakPointCritSFX.Get(), 0.78f, bWasKill ? 1.24f : 1.12f);
	}
	else if (HitResult == ECombatHitResult::ArmorDeflected && ArmorDeflectSFX != nullptr)
	{
		UGameplayStatics::PlaySound2D(this, ArmorDeflectSFX.Get(), 0.58f, 1.18f);
	}
	else if (NormalHitSFX != nullptr)
	{
		UGameplayStatics::PlaySound2D(this, NormalHitSFX.Get(), 0.55f, bWasKill ? 1.15f : 1.0f);
	}

	if (bWasKill && KillConfirmSFX != nullptr)
	{
		UGameplayStatics::PlaySound2D(this, KillConfirmSFX.Get(), 0.70f, 1.18f);
	}
}

void AAscensionHUD::TriggerDamageFlash(float Intensity)
{
	if (GetWorld() == nullptr)
	{
		return;
	}

	DamageFlashStartTime = GetWorld()->GetRealTimeSeconds();
	DamageFlashIntensity = FMath::Clamp(Intensity, 0.15f, 1.0f);
}

void AAscensionHUD::SetTrackedBoss(AActor* Boss, const FText& BossName, float Phase2ThresholdPct)
{
	TrackedBossActor = Boss;
	TrackedBossName = BossName;
	BossPhase2ThresholdPct = FMath::Clamp(Phase2ThresholdPct, 0.05f, 0.95f);
	BossBarRevealAlpha = 0.0f;
}

void AAscensionHUD::UpdateBossHealth(float CurrentHP, float MaxHP, int32 Phase, const FText& StatusText)
{
	BossMaxHP = FMath::Max(1.0f, MaxHP);
	BossCurrentHP = FMath::Clamp(CurrentHP, 0.0f, BossMaxHP);
	BossPhase = FMath::Max(1, Phase);
	TrackedBossStatusText = StatusText;
}

void AAscensionHUD::ClearTrackedBoss()
{
	TrackedBossActor.Reset();
	TrackedBossName = FText::GetEmpty();
	TrackedBossStatusText = FText::GetEmpty();
	BossCurrentHP = 0.0f;
	BossPhase = 1;
	BossBarRevealAlpha = 0.0f;
}

void AAscensionHUD::SetDemoComplete(bool bComplete)
{
	bDemoComplete = bComplete;
}

void AAscensionHUD::ShowCheckpointNotification(const FText& Message, float Duration)
{
	if (GetWorld() == nullptr)
	{
		return;
	}

	CheckpointMessage = Message;
	CheckpointNotificationDuration = FMath::Max(0.25f, Duration);
	CheckpointNotificationStartRealTime = GetWorld()->GetRealTimeSeconds();
}

void AAscensionHUD::SetCinematicRevealMode(bool bEnabled, const FText& TitleText, const FText& SubtitleText)
{
	const bool bWasActive = bCinematicRevealActive;
	bCinematicRevealActive = bEnabled;
	if (bEnabled)
	{
		CinematicTitleText = TitleText;
		CinematicSubtitleText = SubtitleText;
		if (!bWasActive)
		{
			CinematicRevealElapsed = 0.0f;
		}
	}
}

void AAscensionHUD::DrawHUD()
{
	Super::DrawHUD();

	if (Canvas == nullptr)
	{
		return;
	}

	const float CenterX = Canvas->ClipX * 0.5f;
	const float CenterY = Canvas->ClipY * 0.5f;
	const UWorld* World = GetWorld();
	const float RealTime = World != nullptr ? World->GetRealTimeSeconds() : 0.0f;
	const float DeltaTime = World != nullptr ? World->GetDeltaSeconds() : 0.016f;

	bool bIsGrappling = false;
	bool bIsConnecting = false;
	bool bCanGrapple = false;
	bool bIsDead = false;
	float PlayerHealth = 100.0f;
	float PlayerMaxHealth = 100.0f;
	bool bHasCharacter = false;
	const AWeaponBase* LootWeapon = nullptr;
	const AWeaponBase* EquippedWeapon = nullptr;
	bool bIsReloading = false;
	if (const APlayerController* PlayerController = GetOwningPlayerController())
	{
		if (const AAscensionCharacter* AscensionCharacter = Cast<AAscensionCharacter>(PlayerController->GetPawn()))
		{
			bHasCharacter = true;
			bIsDead = AscensionCharacter->IsDead();
			PlayerHealth = AscensionCharacter->GetCurrentHealth();
			PlayerMaxHealth = AscensionCharacter->GetMaxHealth();
			if (const UParkourMovementComponent* ParkourComp = AscensionCharacter->GetParkourMovementComponent())
			{
				bIsGrappling = ParkourComp->IsGrappling();
				bIsConnecting = ParkourComp->IsGrappleExtending();
				bCanGrapple = !bIsGrappling && !bIsConnecting && ParkourComp->CanGrappleCurrentAim();
			}
			if (const UWeaponSwapComponent* WeaponSwapComp = AscensionCharacter->GetWeaponSwapComponent())
			{
				LootWeapon = WeaponSwapComp->GetHighlightedLootWeapon();
				EquippedWeapon = WeaponSwapComp->GetCurrentWeapon();
				bIsReloading = WeaponSwapComp->IsReloading();
			}
		}
	}

	const float SafeDelta = FMath::Clamp(DeltaTime, 0.0f, 0.1f);
	const float TargetBarAlpha = bCinematicRevealActive ? 1.0f : 0.0f;
	CinematicBarAlpha = FMath::FInterpConstantTo(CinematicBarAlpha, TargetBarAlpha, SafeDelta, 2.5f);
	if (bCinematicRevealActive)
	{
		CinematicRevealElapsed += SafeDelta;
	}
	else if (CinematicBarAlpha <= KINDA_SMALL_NUMBER)
	{
		CinematicRevealElapsed = 0.0f;
		CinematicTitleText = FText::GetEmpty();
		CinematicSubtitleText = FText::GetEmpty();
	}

	if (TrackedBossActor.IsValid() && !TrackedBossActor->IsActorBeingDestroyed() && !bCinematicRevealActive)
	{
		BossBarRevealAlpha = FMath::FInterpConstantTo(BossBarRevealAlpha, 1.0f, SafeDelta, 2.4f);
	}

	const bool bSuppressGameplayHUD = (bCinematicRevealActive || CinematicBarAlpha > 0.05f) && !bIsDead && !bDemoComplete;
	if (!bSuppressGameplayHUD)
	{
		DrawDamageVignette(Canvas->ClipX, Canvas->ClipY, RealTime);

		FLinearColor ReticleColor(1.0f, 1.0f, 1.0f, 0.85f);
		if (bIsGrappling)
		{
			ReticleColor = FLinearColor(1.0f, 0.48f, 0.08f, 1.0f);
		}
		else if (bIsConnecting)
		{
			ReticleColor = FLinearColor(1.0f, 0.72f, 0.2f, 1.0f);
		}
		else if (bCanGrapple)
		{
			ReticleColor = FLinearColor(0.2f, 0.95f, 1.0f, 1.0f);
		}

		const FLinearColor ShadowColor(0.0f, 0.0f, 0.0f, 0.45f);
		const float Gap = 5.0f;
		const float ArmLength = 7.0f;
		const float Thickness = 1.5f;

		// Center dot
		DrawRect(ShadowColor, CenterX - 2.0f, CenterY - 2.0f, 4.0f, 4.0f);
		DrawRect(ReticleColor, CenterX - 1.5f, CenterY - 1.5f, 3.0f, 3.0f);

		// Crosshair ticks
		DrawLine(CenterX - Gap - ArmLength, CenterY, CenterX - Gap, CenterY, ReticleColor, Thickness);
		DrawLine(CenterX + Gap, CenterY, CenterX + Gap + ArmLength, CenterY, ReticleColor, Thickness);
		DrawLine(CenterX, CenterY - Gap - ArmLength, CenterX, CenterY - Gap, ReticleColor, Thickness);
		DrawLine(CenterX, CenterY + Gap, CenterX, CenterY + Gap + ArmLength, ReticleColor, Thickness);

		DrawHitmarker(CenterX, CenterY, RealTime);

		if (bCanGrapple || bIsConnecting || bIsGrappling)
		{
			const float DiamondRadius = bCanGrapple ? 15.0f : (bIsConnecting ? 12.5f : 10.0f);
			const float DiamondThickness = 2.0f;
			DrawLine(CenterX, CenterY - DiamondRadius, CenterX + DiamondRadius, CenterY, ReticleColor, DiamondThickness);
			DrawLine(CenterX + DiamondRadius, CenterY, CenterX, CenterY + DiamondRadius, ReticleColor, DiamondThickness);
			DrawLine(CenterX, CenterY + DiamondRadius, CenterX - DiamondRadius, CenterY, ReticleColor, DiamondThickness);
			DrawLine(CenterX - DiamondRadius, CenterY, CenterX, CenterY - DiamondRadius, ReticleColor, DiamondThickness);

			if (bCanGrapple && GEngine != nullptr)
			{
				UFont* PromptFont = GEngine->GetSmallFont();
				const FString PromptText = TEXT("[MB4] GRAPPLE");
				float TextWidth = 0.0f;
				float TextHeight = 0.0f;
				GetTextSize(PromptText, TextWidth, TextHeight, PromptFont);
				DrawText(PromptText, ReticleColor, CenterX - TextWidth * 0.5f, CenterY + 24.0f, PromptFont);
			}
		}

		if (LootWeapon != nullptr && GEngine != nullptr)
		{
			UFont* PromptFont = GEngine->GetSmallFont();
			const FString LootText = FString::Printf(TEXT("[E] PICK UP %s"), *LootWeapon->GetDisplayName().ToString().ToUpper());
			float TextWidth = 0.0f;
			float TextHeight = 0.0f;
			GetTextSize(LootText, TextWidth, TextHeight, PromptFont);
			const float LootY = bCanGrapple ? (CenterY + 46.0f) : (CenterY + 24.0f);
			DrawText(LootText, FLinearColor(0.95f, 0.95f, 0.45f, 1.0f), CenterX - TextWidth * 0.5f, LootY, PromptFont);
		}

		if (EquippedWeapon != nullptr && GEngine != nullptr)
		{
			UFont* HudFont = GEngine->GetMediumFont() != nullptr ? GEngine->GetMediumFont() : GEngine->GetSmallFont();
			const FString WeaponTitle = EquippedWeapon->GetDisplayName().ToString().ToUpper();
			const FString AmmoText = bIsReloading
				? FString::Printf(TEXT("%s  |  RELOADING..."), *WeaponTitle)
				: FString::Printf(TEXT("%s  |  %d / %d"), *WeaponTitle, EquippedWeapon->GetCurrentAmmo(), EquippedWeapon->GetReserveAmmo());
			float TextWidth = 0.0f;
			float TextHeight = 0.0f;
			GetTextSize(AmmoText, TextWidth, TextHeight, HudFont);
			const FLinearColor AmmoColor = (EquippedWeapon->GetCurrentAmmo() == 0 && !bIsReloading)
				? FLinearColor(1.0f, 0.35f, 0.25f, 1.0f)
				: FLinearColor(0.95f, 0.97f, 1.0f, 0.95f);
			DrawText(AmmoText, AmmoColor, Canvas->ClipX - TextWidth - 36.0f, Canvas->ClipY - TextHeight - 36.0f, HudFont);
		}

		if (bHasCharacter)
		{
			DrawPlayerHealthBar(Canvas->ClipX, Canvas->ClipY, PlayerHealth, PlayerMaxHealth, DeltaTime, RealTime);
		}

		DrawBossHealthBar(Canvas->ClipX);

		if (const UAscensionCloudSubsystem* Cloud = UAscensionCloudSubsystem::Get(this))
		{
			if (GEngine != nullptr && Cloud->IsTelemetryEnabled())
			{
				UFont* CloudFont = GEngine->GetSmallFont();
				const FString StatusText = Cloud->GetHUDStatusText();
				float CloudW = 0.0f;
				float CloudH = 0.0f;
				GetTextSize(StatusText, CloudW, CloudH, CloudFont);
				DrawRect(FLinearColor(0.02f, 0.04f, 0.07f, 0.65f), 28.0f, 22.0f, CloudW + 20.0f, CloudH + 10.0f);
				const FLinearColor CloudColor = Cloud->IsConnected()
					? FLinearColor(0.22f, 0.94f, 0.86f, 0.95f)
					: FLinearColor(0.62f, 0.68f, 0.76f, 0.82f);
				DrawText(StatusText, CloudColor, 38.0f, 27.0f, CloudFont);
			}
		}

		if (!CheckpointMessage.IsEmpty() && GEngine != nullptr)
		{
			const double Elapsed = static_cast<double>(RealTime) - CheckpointNotificationStartRealTime;
			if (Elapsed >= 0.0 && Elapsed < static_cast<double>(CheckpointNotificationDuration))
			{
				const float Alpha = 1.0f - FMath::Clamp(
					static_cast<float>(Elapsed) / CheckpointNotificationDuration,
					0.0f,
					1.0f);
				UFont* NotifyFont = GEngine->GetSmallFont();
				const FString NotifyStr = CheckpointMessage.ToString().ToUpper();
				float NotifyW = 0.0f;
				float NotifyH = 0.0f;
				GetTextSize(NotifyStr, NotifyW, NotifyH, NotifyFont);
				const float BoxW = NotifyW + 32.0f;
				const float BoxH = NotifyH + 12.0f;
				const float BoxX = (Canvas->ClipX - BoxW) * 0.5f;
				const float BoxY = 82.0f;
				DrawRect(FLinearColor(0.02f, 0.04f, 0.06f, 0.65f * Alpha), BoxX, BoxY, BoxW, BoxH);
				DrawText(
					NotifyStr,
					FLinearColor(0.25f, 0.95f, 0.85f, Alpha),
					(Canvas->ClipX - NotifyW) * 0.5f,
					BoxY + (BoxH - NotifyH) * 0.5f,
					NotifyFont);
			}
		}
	}

	if (CinematicBarAlpha > KINDA_SMALL_NUMBER && !bIsDead && !bDemoComplete)
	{
		DrawCinematicLetterbox(Canvas->ClipX, Canvas->ClipY);
	}

	if (bIsDead)
	{
		DrawCenteredBanner(
			Canvas->ClipX,
			Canvas->ClipY,
			TEXT("YOU DIED \u2014 Respawning... [R]"),
			FLinearColor(1.0f, 0.25f, 0.22f, 1.0f));
	}
	else if (bDemoComplete)
	{
		DrawCenteredBanner(
			Canvas->ClipX,
			Canvas->ClipY,
			TEXT("DEMO COMPLETE \u2014 Press [R] to Replay"),
			FLinearColor(0.25f, 0.95f, 0.72f, 1.0f));
	}
}

void AAscensionHUD::DrawDamageVignette(float ClipX, float ClipY, float WorldTime)
{
	const float Elapsed = WorldTime - DamageFlashStartTime;
	if (Elapsed < 0.0f || Elapsed >= DamageFlashDuration || DamageFlashIntensity <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	const float Fade = 1.0f - (Elapsed / DamageFlashDuration);
	const float Alpha = FMath::Pow(Fade, 1.5f) * 0.48f * DamageFlashIntensity;
	constexpr int32 StripCount = 4;
	const float MaxThicknessX = ClipX * 0.08f;
	const float MaxThicknessY = ClipY * 0.10f;

	for (int32 i = 0; i < StripCount; ++i)
	{
		const float StepFrac = 1.0f - (static_cast<float>(i) / static_cast<float>(StripCount));
		const float StripAlpha = Alpha * (0.38f * StepFrac);
		const FLinearColor VignetteColor(0.85f, 0.04f, 0.04f, StripAlpha);
		const float EdgeW = MaxThicknessX * ((static_cast<float>(i) + 1.0f) / static_cast<float>(StripCount));
		const float EdgeH = MaxThicknessY * ((static_cast<float>(i) + 1.0f) / static_cast<float>(StripCount));

		DrawRect(VignetteColor, 0.0f, 0.0f, ClipX, EdgeH);
		DrawRect(VignetteColor, 0.0f, ClipY - EdgeH, ClipX, EdgeH);
		DrawRect(VignetteColor, 0.0f, EdgeH, EdgeW, ClipY - EdgeH * 2.0f);
		DrawRect(VignetteColor, ClipX - EdgeW, EdgeH, EdgeW, ClipY - EdgeH * 2.0f);
	}
}

void AAscensionHUD::DrawHitmarker(float CenterX, float CenterY, float WorldTime)
{
	const float Elapsed = WorldTime - HitmarkerStartTime;
	if (Elapsed < 0.0f || Elapsed >= HitmarkerDuration)
	{
		return;
	}

	const float Norm = FMath::Clamp(Elapsed / HitmarkerDuration, 0.0f, 1.0f);
	const float Alpha = 1.0f - FMath::Pow(Norm, 1.6f);

	FLinearColor Color(1.0f, 1.0f, 1.0f, Alpha);
	float InnerGap = 8.0f;
	float TickLen = 8.0f;
	float Thickness = 2.0f;

	if (LastHitResult == ECombatHitResult::WeakPointCrit)
	{
		Color = FLinearColor(1.0f, 0.72f, 0.12f, Alpha);
		InnerGap = 9.0f;
		TickLen = 13.0f;
		Thickness = 2.6f;
	}
	else if (LastHitResult == ECombatHitResult::ArmorDeflected)
	{
		Color = FLinearColor(0.62f, 0.66f, 0.72f, Alpha * 0.9f);
		InnerGap = 3.0f;
		TickLen = 8.0f;
		Thickness = 1.8f;
	}

	constexpr float InvSqrt2 = 0.70710678f;
	auto DrawDiagonalTicks = [&](float StartDist, float EndDist, const FLinearColor& TickColor, float LineThick)
	{
		const float S = StartDist * InvSqrt2;
		const float E = EndDist * InvSqrt2;
		DrawLine(CenterX - S, CenterY - S, CenterX - E, CenterY - E, TickColor, LineThick);
		DrawLine(CenterX + S, CenterY - S, CenterX + E, CenterY - E, TickColor, LineThick);
		DrawLine(CenterX - S, CenterY + S, CenterX - E, CenterY + E, TickColor, LineThick);
		DrawLine(CenterX + S, CenterY + S, CenterX + E, CenterY + E, TickColor, LineThick);
	};

	DrawDiagonalTicks(InnerGap, InnerGap + TickLen, Color, Thickness);

	if (bLastHitWasKill)
	{
		// Double-flash outer ring echo on kill.
		const float SecondPulse = FMath::Abs(FMath::Sin(Norm * PI * 2.0f));
		const FLinearColor KillColor(1.0f, 0.30f, 0.16f, Alpha * FMath::Max(0.45f, SecondPulse));
		const float OuterStart = InnerGap + TickLen + 3.0f + Norm * 5.0f;
		DrawDiagonalTicks(OuterStart, OuterStart + 7.5f, KillColor, 2.3f);
	}
}

void AAscensionHUD::DrawPlayerHealthBar(float ClipX, float ClipY, float CurrentHP, float MaxHP, float DeltaTime, float WorldTime)
{
	const float ClampedMax = FMath::Max(1.0f, MaxHP);
	const float ClampedHP = FMath::Clamp(CurrentHP, 0.0f, ClampedMax);

	if (LastObservedHealth < 0.0f || ClampedHP > LastObservedHealth)
	{
		DisplayedTrailHealth = ClampedHP;
		TrailHoldEndTime = WorldTime;
	}
	else if (ClampedHP < LastObservedHealth)
	{
		if (DisplayedTrailHealth < LastObservedHealth)
		{
			DisplayedTrailHealth = LastObservedHealth;
		}
		TrailHoldEndTime = WorldTime + 0.25f;
	}
	LastObservedHealth = ClampedHP;

	if (WorldTime >= TrailHoldEndTime && DisplayedTrailHealth > ClampedHP)
	{
		DisplayedTrailHealth = FMath::FInterpConstantTo(DisplayedTrailHealth, ClampedHP, DeltaTime, ClampedMax * 0.55f);
	}
	else if (DisplayedTrailHealth < ClampedHP)
	{
		DisplayedTrailHealth = ClampedHP;
	}

	const float BarWidth = FMath::Clamp(ClipX * 0.20f, 220.0f, 320.0f);
	const float BarHeight = 14.0f;
	const float MarginX = 36.0f;
	const float MarginY = 36.0f;
	const float BarX = MarginX;
	const float BarY = ClipY - MarginY - BarHeight;

	const float FillFrac = ClampedHP / ClampedMax;
	const float TrailFrac = FMath::Clamp(DisplayedTrailHealth / ClampedMax, FillFrac, 1.0f);

	DrawRect(FLinearColor(0.03f, 0.04f, 0.06f, 0.72f), BarX - 3.0f, BarY - 3.0f, BarWidth + 6.0f, BarHeight + 6.0f);
	DrawRect(FLinearColor(0.12f, 0.14f, 0.18f, 0.85f), BarX, BarY, BarWidth, BarHeight);

	if (TrailFrac > FillFrac + 0.002f)
	{
		DrawRect(FLinearColor(0.95f, 0.55f, 0.18f, 0.80f), BarX, BarY, BarWidth * TrailFrac, BarHeight);
	}

	FLinearColor FillColor(0.18f, 0.88f, 0.68f, 0.95f);
	if (FillFrac < 0.30f)
	{
		const float Pulse = 0.65f + 0.35f * FMath::Abs(FMath::Sin(WorldTime * 8.0f));
		FillColor = FLinearColor(1.0f, 0.22f, 0.20f, Pulse);
	}
	else if (FillFrac < 0.60f)
	{
		FillColor = FLinearColor(0.95f, 0.78f, 0.20f, 0.95f);
	}

	if (FillFrac > 0.0f)
	{
		DrawRect(FillColor, BarX, BarY, BarWidth * FillFrac, BarHeight);
	}

	if (GEngine != nullptr)
	{
		UFont* HudFont = GEngine->GetMediumFont() != nullptr ? GEngine->GetMediumFont() : GEngine->GetSmallFont();
		const FString HPText = FString::Printf(TEXT("HP  %d / %d"), FMath::CeilToInt(ClampedHP), FMath::RoundToInt(ClampedMax));
		float TextWidth = 0.0f;
		float TextHeight = 0.0f;
		GetTextSize(HPText, TextWidth, TextHeight, HudFont);
		DrawText(HPText, FillColor, BarX, BarY - TextHeight - 4.0f, HudFont);
	}
}

void AAscensionHUD::DrawBossHealthBar(float ClipX)
{
	if (!TrackedBossActor.IsValid() || TrackedBossActor->IsActorBeingDestroyed())
	{
		return;
	}

	const float RevealAlpha = FMath::InterpEaseOut(0.0f, 1.0f, FMath::Clamp(BossBarRevealAlpha, 0.0f, 1.0f), 2.0f);
	if (RevealAlpha <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	const float BarWidth = FMath::Clamp(ClipX * 0.42f, 360.0f, 640.0f);
	const float BarHeight = 14.0f;
	const float BarX = (ClipX - BarWidth) * 0.5f;
	const float BarY = 48.0f - 12.0f * (1.0f - RevealAlpha);
	const float FillFrac = FMath::Clamp(BossCurrentHP / FMath::Max(1.0f, BossMaxHP), 0.0f, 1.0f);

	DrawRect(FLinearColor(0.03f, 0.03f, 0.05f, 0.78f * RevealAlpha), BarX - 3.0f, BarY - 3.0f, BarWidth + 6.0f, BarHeight + 6.0f);
	DrawRect(FLinearColor(0.14f, 0.12f, 0.16f, 0.90f * RevealAlpha), BarX, BarY, BarWidth, BarHeight);

	const FLinearColor BossColor = BossPhase >= 2
		? FLinearColor(1.0f, 0.36f, 0.12f, 0.95f * RevealAlpha)
		: FLinearColor(0.92f, 0.18f, 0.24f, 0.95f * RevealAlpha);
	if (FillFrac > 0.0f)
	{
		DrawRect(BossColor, BarX, BarY, BarWidth * FillFrac, BarHeight);
	}

	// Phase 2 threshold tick
	const float ThresholdX = BarX + BarWidth * BossPhase2ThresholdPct;
	DrawLine(ThresholdX, BarY - 2.0f, ThresholdX, BarY + BarHeight + 2.0f, FLinearColor(1.0f, 0.92f, 0.55f, 0.95f * RevealAlpha), 2.0f);

	if (GEngine != nullptr)
	{
		UFont* TitleFont = GEngine->GetMediumFont() != nullptr ? GEngine->GetMediumFont() : GEngine->GetSmallFont();
		const FString BossHeader = TrackedBossStatusText.IsEmpty()
			? FString::Printf(TEXT("%s  |  PHASE %d"), *TrackedBossName.ToString().ToUpper(), BossPhase)
			: FString::Printf(TEXT("%s  |  PHASE %d  (%s)"), *TrackedBossName.ToString().ToUpper(), BossPhase, *TrackedBossStatusText.ToString().ToUpper());
		float TextWidth = 0.0f;
		float TextHeight = 0.0f;
		GetTextSize(BossHeader, TextWidth, TextHeight, TitleFont);
		DrawText(BossHeader, FLinearColor(1.0f, 0.92f, 0.88f, 0.98f * RevealAlpha), (ClipX - TextWidth) * 0.5f, BarY - TextHeight - 6.0f, TitleFont);
	}
}

void AAscensionHUD::DrawCinematicLetterbox(float ClipX, float ClipY)
{
	const float EasedBar = FMath::InterpEaseInOut(0.0f, 1.0f, FMath::Clamp(CinematicBarAlpha, 0.0f, 1.0f), 2.2f);
	const float BarHeight = ClipY * 0.125f * EasedBar;
	if (BarHeight <= 0.5f)
	{
		return;
	}

	const FLinearColor LetterboxColor(0.0f, 0.0f, 0.0f, 0.98f);
	DrawRect(LetterboxColor, 0.0f, 0.0f, ClipX, BarHeight);
	DrawRect(LetterboxColor, 0.0f, ClipY - BarHeight, ClipX, BarHeight);

	const FLinearColor AccentLineColor(1.0f, 0.36f, 0.12f, 0.72f * EasedBar);
	DrawRect(AccentLineColor, 0.0f, BarHeight - 2.0f, ClipX, 2.0f);
	DrawRect(AccentLineColor, 0.0f, ClipY - BarHeight, ClipX, 2.0f);

	if (GEngine != nullptr && !CinematicTitleText.IsEmpty())
	{
		const float FadeInAlpha = FMath::Clamp((CinematicRevealElapsed - 0.50f) / 0.40f, 0.0f, 1.0f);
		const float CardAlpha = FadeInAlpha * EasedBar;
		if (CardAlpha > 0.02f)
		{
			UFont* TitleFont = GEngine->GetLargeFont() != nullptr ? GEngine->GetLargeFont() : GEngine->GetMediumFont();
			UFont* SubtitleFont = GEngine->GetSmallFont() != nullptr ? GEngine->GetSmallFont() : TitleFont;

			const FString TitleStr = CinematicTitleText.ToString().ToUpper();
			const FString SubtitleStr = CinematicSubtitleText.IsEmpty() ? FString() : CinematicSubtitleText.ToString().ToUpper();

			float TitleW = 0.0f;
			float TitleH = 0.0f;
			GetTextSize(TitleStr, TitleW, TitleH, TitleFont);

			float SubW = 0.0f;
			float SubH = 0.0f;
			if (!SubtitleStr.IsEmpty())
			{
				GetTextSize(SubtitleStr, SubW, SubH, SubtitleFont);
			}

			const float SlideOffset = (1.0f - FadeInAlpha) * 18.0f;
			const float PlateW = FMath::Max(FMath::Max(TitleW, SubW) + 96.0f, 440.0f);
			const float PlateH = TitleH + (SubtitleStr.IsEmpty() ? 22.0f : (SubH + 34.0f));
			const float PlateX = (ClipX - PlateW) * 0.5f;
			const float PlateY = (ClipY - ClipY * 0.125f) - PlateH - 28.0f + SlideOffset;

			DrawRect(FLinearColor(0.02f, 0.02f, 0.04f, 0.72f * CardAlpha), PlateX, PlateY, PlateW, PlateH);
			DrawRect(FLinearColor(1.0f, 0.42f, 0.14f, 0.92f * CardAlpha), PlateX, PlateY, PlateW, 2.0f);
			DrawText(
				TitleStr,
				FLinearColor(1.0f, 0.93f, 0.84f, 0.98f * CardAlpha),
				(ClipX - TitleW) * 0.5f,
				PlateY + 10.0f,
				TitleFont);

			if (!SubtitleStr.IsEmpty())
			{
				DrawText(
					SubtitleStr,
					FLinearColor(1.0f, 0.56f, 0.24f, 0.92f * CardAlpha),
					(ClipX - SubW) * 0.5f,
					PlateY + 16.0f + TitleH,
					SubtitleFont);
			}
		}
	}

	if (GEngine != nullptr && bCinematicRevealActive && CinematicRevealElapsed >= 0.60f)
	{
		const float SkipAlpha = FMath::Clamp((CinematicRevealElapsed - 0.60f) / 0.25f, 0.0f, 1.0f) * EasedBar;
		UFont* HintFont = GEngine->GetSmallFont();
		const FString SkipStr = TEXT("[SPACE / ESC] SKIP");
		float SkipW = 0.0f;
		float SkipH = 0.0f;
		GetTextSize(SkipStr, SkipW, SkipH, HintFont);
		DrawText(
			SkipStr,
			FLinearColor(0.75f, 0.78f, 0.82f, 0.72f * SkipAlpha),
			ClipX - SkipW - 36.0f,
			ClipY - BarHeight * 0.5f - SkipH * 0.5f,
			HintFont);
	}
}

void AAscensionHUD::DrawCenteredBanner(float ClipX, float ClipY, const FString& Title, const FLinearColor& AccentColor)
{
	if (GEngine == nullptr)
	{
		return;
	}

	UFont* BannerFont = GEngine->GetLargeFont() != nullptr ? GEngine->GetLargeFont() : GEngine->GetMediumFont();
	float TextWidth = 0.0f;
	float TextHeight = 0.0f;
	GetTextSize(Title, TextWidth, TextHeight, BannerFont);

	const float BoxWidth = FMath::Max(TextWidth + 64.0f, 360.0f);
	const float BoxHeight = TextHeight + 28.0f;
	const float BoxX = (ClipX - BoxWidth) * 0.5f;
	const float BoxY = ClipY * 0.34f - BoxHeight * 0.5f;

	DrawRect(FLinearColor(0.02f, 0.02f, 0.04f, 0.80f), BoxX, BoxY, BoxWidth, BoxHeight);
	DrawRect(AccentColor, BoxX, BoxY, BoxWidth, 3.0f);
	DrawRect(AccentColor, BoxX, BoxY + BoxHeight - 3.0f, BoxWidth, 3.0f);
	DrawText(Title, AccentColor, (ClipX - TextWidth) * 0.5f, BoxY + (BoxHeight - TextHeight) * 0.5f, BannerFont);
}
