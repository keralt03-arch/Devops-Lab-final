// Copyright Epic Games, Inc. All Rights Reserved.

#include "AscensionHUD.h"
#include "AscensionBossBase.h"
#include "AscensionCharacter.h"
#include "AscensionCloudSubsystem.h"
#include "ParkourMovementComponent.h"
#include "WeaponBase.h"
#include "WeaponConfigDataAsset.h"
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
	HitmarkerDuration = bWasKill ? 0.30f : 0.19f;

	if (HitResult == ECombatHitResult::WeakPointCrit && WeakPointCritSFX != nullptr)
	{
		UGameplayStatics::PlaySound2D(this, WeakPointCritSFX.Get(), 0.80f, bWasKill ? 1.22f : 1.10f);
	}
	else if (HitResult == ECombatHitResult::ArmorDeflected && ArmorDeflectSFX != nullptr)
	{
		UGameplayStatics::PlaySound2D(this, ArmorDeflectSFX.Get(), 0.60f, 1.15f);
	}
	else if (NormalHitSFX != nullptr)
	{
		UGameplayStatics::PlaySound2D(this, NormalHitSFX.Get(), 0.56f, bWasKill ? 1.14f : 1.0f);
	}

	if (bWasKill && KillConfirmSFX != nullptr)
	{
		UGameplayStatics::PlaySound2D(this, KillConfirmSFX.Get(), 0.72f, 1.16f);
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
	BossDisplayedTrailHP = -1.0f;
	BossLastObservedHP = -1.0f;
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
	BossDisplayedTrailHP = -1.0f;
	BossLastObservedHP = -1.0f;
	BossPhase = 1;
	BossBarRevealAlpha = 0.0f;
}

void AAscensionHUD::SetDemoComplete(bool bComplete)
{
	bDemoComplete = bComplete;
	if (bComplete)
	{
		bTutorialPromptDesired = false;
	}
}

void AAscensionHUD::ShowCheckpointNotification(const FText& Message, float Duration)
{
	if (GetWorld() == nullptr)
	{
		return;
	}

	CheckpointMessage = Message;
	CheckpointNotificationDuration = FMath::Max(0.35f, Duration);
	CheckpointNotificationStartRealTime = GetWorld()->GetRealTimeSeconds();
}

void AAscensionHUD::ShowTutorialPrompt(
	FName TutorialId,
	const FText& KeycapText,
	const FText& ActionTitle,
	const FText& SubText,
	float AutoDismissDuration)
{
	if (GetWorld() == nullptr)
	{
		return;
	}

	ActiveTutorialId = TutorialId;
	TutorialKeycapText = KeycapText;
	TutorialTitleText = ActionTitle;
	TutorialSubText = SubText;
	TutorialAutoDismissDuration = FMath::Max(1.0f, AutoDismissDuration);
	TutorialPromptStartRealTime = GetWorld()->GetRealTimeSeconds();
	bTutorialPromptDesired = true;
}

bool AAscensionHUD::DismissTutorialPrompt(FName TutorialId)
{
	if (!bTutorialPromptDesired)
	{
		return false;
	}
	if (TutorialId != NAME_None && ActiveTutorialId != NAME_None && TutorialId != ActiveTutorialId)
	{
		return false;
	}
	bTutorialPromptDesired = false;
	return true;
}

void AAscensionHUD::SetCinematicRevealMode(bool bEnabled, const FText& TitleText, const FText& SubtitleText)
{
	const bool bWasActive = bCinematicRevealActive;
	bCinematicRevealActive = bEnabled;
	if (bEnabled)
	{
		bTutorialPromptDesired = false;
		CinematicTitleText = TitleText;
		CinematicSubtitleText = SubtitleText;
		if (!bWasActive)
		{
			CinematicRevealElapsed = 0.0f;
		}
	}
}

void AAscensionHUD::DrawChamferedPanel(
	float X,
	float Y,
	float W,
	float H,
	float Cut,
	const FLinearColor& FillColor,
	const FLinearColor& BorderColor,
	float BorderThickness)
{
	if (Canvas == nullptr || W <= 1.0f || H <= 1.0f)
	{
		return;
	}

	const float C = FMath::Clamp(Cut, 0.0f, FMath::Min(W, H) * 0.45f);
	// Angled sci-fi hexagon: top-right & bottom-left chamfered cuts
	const FVector2D P0(X, Y);
	const FVector2D P1(X + W - C, Y);
	const FVector2D P2(X + W, Y + C);
	const FVector2D P3(X + W, Y + H);
	const FVector2D P4(X + C, Y + H);
	const FVector2D P5(X, Y + H - C);

	if (FillColor.A > KINDA_SMALL_NUMBER)
	{
		const FVector2D Center(X + W * 0.5f, Y + H * 0.5f);
		const FVector2D Verts[6] = { P0, P1, P2, P3, P4, P5 };
		TArray<FCanvasUVTri> Tris;
		Tris.Reserve(6);
		for (int32 i = 0; i < 6; ++i)
		{
			FCanvasUVTri Tri;
			Tri.V0_Pos = Center;
			Tri.V0_UV = FVector2D(0.5f, 0.5f);
			Tri.V0_Color = FillColor;
			Tri.V1_Pos = Verts[i];
			Tri.V1_UV = FVector2D(0.5f, 0.5f);
			Tri.V1_Color = FillColor;
			Tri.V2_Pos = Verts[(i + 1) % 6];
			Tri.V2_UV = FVector2D(0.5f, 0.5f);
			Tri.V2_Color = FillColor;
			Tris.Add(Tri);
		}
		Canvas->K2_DrawTriangle(nullptr, Tris);
	}

	if (BorderColor.A > KINDA_SMALL_NUMBER && BorderThickness > 0.0f)
	{
		DrawLine(P0.X, P0.Y, P1.X, P1.Y, BorderColor, BorderThickness);
		DrawLine(P1.X, P1.Y, P2.X, P2.Y, BorderColor, BorderThickness);
		DrawLine(P2.X, P2.Y, P3.X, P3.Y, BorderColor, BorderThickness);
		DrawLine(P3.X, P3.Y, P4.X, P4.Y, BorderColor, BorderThickness);
		DrawLine(P4.X, P4.Y, P5.X, P5.Y, BorderColor, BorderThickness);
		DrawLine(P5.X, P5.Y, P0.X, P0.Y, BorderColor, BorderThickness);
	}
}

void AAscensionHUD::DrawDiamondShape(
	float CX,
	float CY,
	float Radius,
	bool bFilled,
	const FLinearColor& Color,
	float OutlineThickness)
{
	if (Canvas == nullptr || Radius <= 0.5f)
	{
		return;
	}

	const FVector2D Top(CX, CY - Radius);
	const FVector2D Right(CX + Radius, CY);
	const FVector2D Bottom(CX, CY + Radius);
	const FVector2D Left(CX - Radius, CY);

	if (bFilled)
	{
		TArray<FCanvasUVTri> Tris;
		Tris.SetNum(2);
		Tris[0].V0_Pos = Top;    Tris[0].V0_Color = Color;
		Tris[0].V1_Pos = Right;  Tris[0].V1_Color = Color;
		Tris[0].V2_Pos = Bottom; Tris[0].V2_Color = Color;

		Tris[1].V0_Pos = Top;    Tris[1].V0_Color = Color;
		Tris[1].V1_Pos = Bottom; Tris[1].V1_Color = Color;
		Tris[1].V2_Pos = Left;   Tris[1].V2_Color = Color;
		Canvas->K2_DrawTriangle(nullptr, Tris);
	}

	DrawLine(Top.X, Top.Y, Right.X, Right.Y, Color, OutlineThickness);
	DrawLine(Right.X, Right.Y, Bottom.X, Bottom.Y, Color, OutlineThickness);
	DrawLine(Bottom.X, Bottom.Y, Left.X, Left.Y, Color, OutlineThickness);
	DrawLine(Left.X, Left.Y, Top.X, Top.Y, Color, OutlineThickness);
}

void AAscensionHUD::DrawKeycapBadge(
	float X,
	float Y,
	const FString& KeyText,
	const FString& LabelText,
	const FLinearColor& AccentColor,
	float Alpha,
	float FillFraction)
{
	if (GEngine == nullptr || Alpha <= 0.01f)
	{
		return;
	}

	UFont* SmallFont = GEngine->GetSmallFont();
	float KeyW = 0.0f;
	float KeyH = 0.0f;
	GetTextSize(KeyText, KeyW, KeyH, SmallFont);

	const float CapW = FMath::Max(KeyW + 14.0f, 26.0f);
	const float CapH = KeyH + 6.0f;

	DrawRect(FLinearColor(0.03f, 0.05f, 0.09f, 0.86f * Alpha), X, Y, CapW, CapH);
	if (FillFraction > 0.01f)
	{
		DrawRect(FLinearColor(AccentColor.R, AccentColor.G, AccentColor.B, 0.25f * Alpha), X, Y + CapH * (1.0f - FillFraction), CapW, CapH * FillFraction);
	}
	DrawRect(FLinearColor(AccentColor.R, AccentColor.G, AccentColor.B, 0.90f * Alpha), X, Y + CapH - 2.0f, CapW * FMath::Clamp(FillFraction, 0.0f, 1.0f), 2.0f);
	DrawText(KeyText, FLinearColor(0.96f, 0.98f, 1.0f, 0.96f * Alpha), X + (CapW - KeyW) * 0.5f, Y + 3.0f, SmallFont);

	if (!LabelText.IsEmpty())
	{
		DrawText(LabelText, FLinearColor(0.74f, 0.82f, 0.90f, 0.88f * Alpha), X + CapW + 6.0f, Y + 3.0f, SmallFont);
	}
}

void AAscensionHUD::DrawHUD()
{
	Super::DrawHUD();

	if (Canvas == nullptr)
	{
		return;
	}

	const float ClipX = Canvas->ClipX;
	const float ClipY = Canvas->ClipY;
	const float CenterX = ClipX * 0.5f;
	const float CenterY = ClipY * 0.5f;
	const UWorld* World = GetWorld();
	const float RealTime = World != nullptr ? World->GetRealTimeSeconds() : 0.0f;
	const float DeltaTime = World != nullptr ? World->GetDeltaSeconds() : 0.016f;
	const float SafeDelta = FMath::Clamp(DeltaTime, 0.0f, 0.1f);

	const AAscensionCharacter* AscensionCharacter = nullptr;
	const UParkourMovementComponent* ParkourComp = nullptr;
	const UWeaponSwapComponent* WeaponSwapComp = nullptr;
	const AWeaponBase* LootWeapon = nullptr;

	bool bIsGrappling = false;
	bool bIsConnecting = false;
	bool bCanGrapple = false;
	bool bIsDead = false;
	float PlayerHealth = 100.0f;
	float PlayerMaxHealth = 100.0f;

	if (const APlayerController* PlayerController = GetOwningPlayerController())
	{
		AscensionCharacter = Cast<AAscensionCharacter>(PlayerController->GetPawn());
		if (AscensionCharacter != nullptr)
		{
			bIsDead = AscensionCharacter->IsDead();
			PlayerHealth = AscensionCharacter->GetCurrentHealth();
			PlayerMaxHealth = AscensionCharacter->GetMaxHealth();
			ParkourComp = AscensionCharacter->GetParkourMovementComponent();
			if (ParkourComp != nullptr)
			{
				bIsGrappling = ParkourComp->IsGrappling();
				bIsConnecting = ParkourComp->IsGrappleExtending();
				bCanGrapple = !bIsGrappling && !bIsConnecting && ParkourComp->CanGrappleCurrentAim();
			}
			WeaponSwapComp = AscensionCharacter->GetWeaponSwapComponent();
			if (WeaponSwapComp != nullptr)
			{
				LootWeapon = WeaponSwapComp->GetHighlightedLootWeapon();
			}
		}
	}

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
	if (!bSuppressGameplayHUD && !bDemoComplete)
	{
		const float Speed2D = AscensionCharacter != nullptr ? AscensionCharacter->GetCurrentSpeed2D() : 0.0f;
		const float HealthFrac = PlayerMaxHealth > KINDA_SMALL_NUMBER ? (PlayerHealth / PlayerMaxHealth) : 1.0f;

		DrawRadialSpeedLines(ClipX, ClipY, Speed2D, bIsGrappling, RealTime);
		DrawDamageVignette(ClipX, ClipY, HealthFrac, RealTime);

		if (!bIsDead)
		{
			DrawGrappleLockBracket(ClipX, ClipY, CenterX, CenterY, ParkourComp, bCanGrapple, bIsConnecting, bIsGrappling, RealTime);
			DrawDynamicCrosshair(CenterX, CenterY, AscensionCharacter, ParkourComp, WeaponSwapComp, bCanGrapple, bIsConnecting, bIsGrappling, SafeDelta);
			DrawHitmarker(CenterX, CenterY, RealTime);

			if (LootWeapon != nullptr)
			{
				DrawLootPromptCard(CenterX, CenterY, LootWeapon->GetDisplayName().ToString().ToUpper(), bCanGrapple, RealTime);
			}
		}

		if (AscensionCharacter != nullptr)
		{
			DrawParkourTelemetryPod(ClipX, ClipY, AscensionCharacter, ParkourComp, SafeDelta);
			DrawPlayerVitalityCard(ClipX, ClipY, PlayerHealth, PlayerMaxHealth, SafeDelta, RealTime);
			DrawWeaponAbilityCard(ClipX, ClipY, AscensionCharacter, WeaponSwapComp, RealTime);
		}

		DrawBossHealthBar(ClipX, SafeDelta, RealTime);
		DrawTutorialPromptBanner(ClipX, ClipY, RealTime, SafeDelta);
		DrawZoneCheckpointToast(ClipX, RealTime);

		if (const UAscensionCloudSubsystem* Cloud = UAscensionCloudSubsystem::Get(this))
		{
			if (GEngine != nullptr && Cloud->IsTelemetryEnabled())
			{
				UFont* CloudFont = GEngine->GetSmallFont();
				const FString StatusText = Cloud->GetHUDStatusText();
				float CloudW = 0.0f;
				float CloudH = 0.0f;
				GetTextSize(StatusText, CloudW, CloudH, CloudFont);
				const FLinearColor CloudColor = Cloud->IsConnected()
					? FLinearColor(0.20f, 0.94f, 0.86f, 0.92f)
					: FLinearColor(0.58f, 0.66f, 0.76f, 0.78f);
				DrawChamferedPanel(
					26.0f,
					20.0f,
					CloudW + 24.0f,
					CloudH + 12.0f,
					6.0f,
					FLinearColor(0.02f, 0.04f, 0.08f, 0.72f),
					FLinearColor(CloudColor.R, CloudColor.G, CloudColor.B, 0.55f),
					1.2f);
				DrawText(StatusText, CloudColor, 38.0f, 26.0f, CloudFont);
			}
		}
	}

	if (CinematicBarAlpha > KINDA_SMALL_NUMBER && !bIsDead && !bDemoComplete)
	{
		DrawCinematicLetterbox(ClipX, ClipY);
	}

	if (bIsDead)
	{
		DrawDeathOverlay(ClipX, ClipY, RealTime);
	}
	else if (bDemoComplete)
	{
		DrawDemoCompleteStatsOverlay(ClipX, ClipY, AscensionCharacter, RealTime);
	}
}

void AAscensionHUD::DrawRadialSpeedLines(float ClipX, float ClipY, float SpeedCmS, bool bGrappling, float RealTime)
{
	const float DesiredIntensity = bGrappling
		? FMath::Clamp((SpeedCmS - 850.0f) / 750.0f, 0.25f, 1.0f)
		: FMath::Clamp((SpeedCmS - 1150.0f) / 850.0f, 0.0f, 1.0f);
	SmoothedSpeedLinesAlpha = FMath::FInterpTo(SmoothedSpeedLinesAlpha, DesiredIntensity, 0.016f, 8.0f);
	if (SmoothedSpeedLinesAlpha <= 0.02f)
	{
		return;
	}

	const float CX = ClipX * 0.5f;
	const float CY = ClipY * 0.5f;
	const float OuterR = FMath::Sqrt(CX * CX + CY * CY);
	constexpr int32 RayCount = 22;

	for (int32 i = 0; i < RayCount; ++i)
	{
		const float Phase = static_cast<float>(i) * 2.39996f + FMath::FloorToFloat(RealTime * 18.0f) * 0.41f;
		const float Angle = (2.0f * PI * static_cast<float>(i)) / static_cast<float>(RayCount) + FMath::Sin(Phase) * 0.08f;
		const FVector2D Dir(FMath::Cos(Angle), FMath::Sin(Angle));
		const float Pulse = 0.5f + 0.5f * FMath::Sin(RealTime * 22.0f + i * 1.7f);
		const float StartDist = OuterR * FMath::Lerp(0.76f, 0.64f, SmoothedSpeedLinesAlpha * Pulse);
		const float EndDist = OuterR * 1.02f;

		const FLinearColor LineColor = (SpeedCmS > 1450.0f || bGrappling)
			? FLinearColor(1.0f, 0.68f, 0.26f, 0.16f * SmoothedSpeedLinesAlpha * Pulse)
			: FLinearColor(0.35f, 0.92f, 1.0f, 0.14f * SmoothedSpeedLinesAlpha * Pulse);

		DrawLine(
			CX + Dir.X * StartDist,
			CY + Dir.Y * StartDist,
			CX + Dir.X * EndDist,
			CY + Dir.Y * EndDist,
			LineColor,
			1.4f);
	}
}

void AAscensionHUD::DrawDamageVignette(float ClipX, float ClipY, float HealthFrac, float WorldTime)
{
	float FlashAlpha = 0.0f;
	const float Elapsed = WorldTime - DamageFlashStartTime;
	if (Elapsed >= 0.0f && Elapsed < DamageFlashDuration && DamageFlashIntensity > KINDA_SMALL_NUMBER)
	{
		const float Fade = 1.0f - (Elapsed / DamageFlashDuration);
		FlashAlpha = FMath::Pow(Fade, 1.5f) * 0.48f * DamageFlashIntensity;
	}

	float LowHPAlpha = 0.0f;
	if (HealthFrac > 0.0f && HealthFrac < 0.30f)
	{
		const float Pulse = 0.45f + 0.55f * FMath::Abs(FMath::Sin(WorldTime * 5.2f));
		LowHPAlpha = FMath::Lerp(0.32f, 0.08f, HealthFrac / 0.30f) * Pulse;
	}

	const float TotalAlpha = FMath::Clamp(FlashAlpha + LowHPAlpha, 0.0f, 0.62f);
	if (TotalAlpha <= 0.005f)
	{
		return;
	}

	constexpr int32 StripCount = 4;
	const float MaxThicknessX = ClipX * 0.085f;
	const float MaxThicknessY = ClipY * 0.105f;

	for (int32 i = 0; i < StripCount; ++i)
	{
		const float StepFrac = 1.0f - (static_cast<float>(i) / static_cast<float>(StripCount));
		const float StripAlpha = TotalAlpha * (0.38f * StepFrac);
		const FLinearColor VignetteColor(0.88f, 0.05f, 0.06f, StripAlpha);
		const float EdgeW = MaxThicknessX * ((static_cast<float>(i) + 1.0f) / static_cast<float>(StripCount));
		const float EdgeH = MaxThicknessY * ((static_cast<float>(i) + 1.0f) / static_cast<float>(StripCount));

		DrawRect(VignetteColor, 0.0f, 0.0f, ClipX, EdgeH);
		DrawRect(VignetteColor, 0.0f, ClipY - EdgeH, ClipX, EdgeH);
		DrawRect(VignetteColor, 0.0f, EdgeH, EdgeW, ClipY - EdgeH * 2.0f);
		DrawRect(VignetteColor, ClipX - EdgeW, EdgeH, EdgeW, ClipY - EdgeH * 2.0f);
	}
}

void AAscensionHUD::DrawDynamicCrosshair(
	float CenterX,
	float CenterY,
	const AAscensionCharacter* Character,
	const UParkourMovementComponent* ParkourComp,
	const UWeaponSwapComponent* WeaponSwapComp,
	bool bCanGrapple,
	bool bIsConnecting,
	bool bIsGrappling,
	float SafeDelta)
{
	FLinearColor ReticleColor(0.94f, 0.98f, 1.0f, 0.88f);
	if (bIsGrappling)
	{
		ReticleColor = FLinearColor(1.0f, 0.50f, 0.10f, 1.0f);
	}
	else if (bIsConnecting)
	{
		ReticleColor = FLinearColor(1.0f, 0.74f, 0.22f, 1.0f);
	}
	else if (bCanGrapple)
	{
		ReticleColor = FLinearColor(0.18f, 0.95f, 1.0f, 1.0f);
	}

	const AWeaponBase* Equipped = WeaponSwapComp != nullptr ? WeaponSwapComp->GetCurrentWeapon() : nullptr;
	const UWeaponConfigDataAsset* Config = Equipped != nullptr ? Equipped->GetWeaponConfig() : nullptr;
	const float Speed2D = Character != nullptr ? Character->GetCurrentSpeed2D() : 0.0f;
	const bool bAirborne = ParkourComp != nullptr && ParkourComp->IsFalling();
	const float RecoilBloom = WeaponSwapComp != nullptr ? WeaponSwapComp->GetRecentRecoilBloomAlpha() : 0.0f;

	float TargetGap = 6.0f + FMath::Clamp(Speed2D / 280.0f, 0.0f, 5.5f) + (bAirborne ? 3.5f : 0.0f) + RecoilBloom * 8.0f;
	if (Config != nullptr)
	{
		TargetGap += Config->SpreadAngleDeg * 2.6f;
	}
	SmoothedCrosshairGap = FMath::FInterpTo(SmoothedCrosshairGap, TargetGap, SafeDelta, 16.0f);

	const FLinearColor ShadowColor(0.0f, 0.0f, 0.0f, 0.52f);
	DrawRect(ShadowColor, CenterX - 2.0f, CenterY - 2.0f, 4.0f, 4.0f);
	DrawRect(ReticleColor, CenterX - 1.5f, CenterY - 1.5f, 3.0f, 3.0f);

	if (Config == nullptr)
	{
		// Minimal sci-fi diamond reticle when empty-handed
		DrawDiamondShape(CenterX, CenterY, SmoothedCrosshairGap * 0.95f, false, ReticleColor, 1.5f);
	}
	else if (Config->PelletsPerShot > 1)
	{
		// Boost Shotgun wide pellet corner brackets
		const float R = FMath::Max(14.0f, SmoothedCrosshairGap);
		const float Corner = 7.5f;
		const float Thick = 1.9f;
		// Top-Left
		DrawLine(CenterX - R, CenterY - R, CenterX - R + Corner, CenterY - R, ReticleColor, Thick);
		DrawLine(CenterX - R, CenterY - R, CenterX - R, CenterY - R + Corner, ReticleColor, Thick);
		// Top-Right
		DrawLine(CenterX + R, CenterY - R, CenterX + R - Corner, CenterY - R, ReticleColor, Thick);
		DrawLine(CenterX + R, CenterY - R, CenterX + R, CenterY - R + Corner, ReticleColor, Thick);
		// Bottom-Left
		DrawLine(CenterX - R, CenterY + R, CenterX - R + Corner, CenterY + R, ReticleColor, Thick);
		DrawLine(CenterX - R, CenterY + R, CenterX - R, CenterY + R - Corner, ReticleColor, Thick);
		// Bottom-Right
		DrawLine(CenterX + R, CenterY + R, CenterX + R - Corner, CenterY + R, ReticleColor, Thick);
		DrawLine(CenterX + R, CenterY + R, CenterX + R, CenterY + R - Corner, ReticleColor, Thick);
	}
	else
	{
		// Precision Assault Rifle 4-tick reticle
		const float Gap = SmoothedCrosshairGap;
		const float Arm = 7.5f;
		const float Thick = 1.7f;
		DrawLine(CenterX - Gap - Arm, CenterY, CenterX - Gap, CenterY, ReticleColor, Thick);
		DrawLine(CenterX + Gap, CenterY, CenterX + Gap + Arm, CenterY, ReticleColor, Thick);
		DrawLine(CenterX, CenterY - Gap - Arm, CenterX, CenterY - Gap, ReticleColor, Thick);
		DrawLine(CenterX, CenterY + Gap, CenterX, CenterY + Gap + Arm, ReticleColor, Thick);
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
	float InnerGap = 8.0f + Norm * 2.5f;
	float TickLen = 8.5f;
	float Thickness = 2.1f;

	if (LastHitResult == ECombatHitResult::WeakPointCrit)
	{
		Color = FLinearColor(1.0f, 0.74f, 0.12f, Alpha);
		InnerGap = 9.5f + Norm * 3.5f;
		TickLen = 13.5f;
		Thickness = 2.8f;
		DrawDiamondShape(CenterX, CenterY, 5.5f + Norm * 3.0f, false, Color, 1.6f);
	}
	else if (LastHitResult == ECombatHitResult::ArmorDeflected)
	{
		Color = FLinearColor(0.60f, 0.65f, 0.72f, Alpha * 0.92f);
		InnerGap = 2.5f;
		TickLen = 8.5f;
		Thickness = 1.9f;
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
		const float SecondPulse = FMath::Abs(FMath::Sin(Norm * PI * 2.0f));
		const FLinearColor KillColor(1.0f, 0.28f, 0.14f, Alpha * FMath::Max(0.48f, SecondPulse));
		const float OuterStart = InnerGap + TickLen + 3.5f + Norm * 6.0f;
		DrawDiagonalTicks(OuterStart, OuterStart + 8.0f, KillColor, 2.4f);
		DrawDiamondShape(CenterX, CenterY, OuterStart * 0.85f, false, KillColor, 1.5f);
	}
}

void AAscensionHUD::DrawGrappleLockBracket(
	float ClipX,
	float ClipY,
	float CenterX,
	float CenterY,
	const UParkourMovementComponent* ParkourComp,
	bool bCanGrapple,
	bool bIsConnecting,
	bool bIsGrappling,
	float RealTime)
{
	if (ParkourComp == nullptr || (!bCanGrapple && !bIsConnecting && !bIsGrappling))
	{
		return;
	}

	FVector WorldTarget = FVector::ZeroVector;
	float DistanceCm = 0.0f;
	if (bIsGrappling || bIsConnecting)
	{
		WorldTarget = ParkourComp->GetGrappleTarget();
		if (const AActor* ParkourOwner = ParkourComp->GetOwner())
		{
			DistanceCm = FVector::Distance(ParkourOwner->GetActorLocation(), WorldTarget);
		}
	}
	else if (!ParkourComp->GetAimedGrapplePreviewTarget(WorldTarget, DistanceCm))
	{
		return;
	}

	float TargetScreenX = CenterX;
	float TargetScreenY = CenterY;
	const FVector Projected = Project(WorldTarget, false);
	if (Projected.Z > 0.0f)
	{
		TargetScreenX = FMath::Clamp(Projected.X, 48.0f, ClipX - 48.0f);
		TargetScreenY = FMath::Clamp(Projected.Y, 48.0f, ClipY - 48.0f);
	}

	const FLinearColor LockColor = bIsGrappling
		? FLinearColor(1.0f, 0.50f, 0.10f, 1.0f)
		: (bIsConnecting ? FLinearColor(1.0f, 0.74f, 0.20f, 1.0f) : FLinearColor(0.18f, 0.95f, 1.0f, 0.96f));

	const float Radius = bIsGrappling ? 14.0f : (18.0f + 2.5f * FMath::Sin(RealTime * 7.0f));
	const float RotRad = RealTime * (bIsGrappling ? 4.2f : 1.8f);

	// Rotating 4-point diamond lock ring over projected world grapple anchor
	FVector2D Pts[4];
	for (int32 i = 0; i < 4; ++i)
	{
		const float A = RotRad + i * (PI * 0.5f);
		Pts[i] = FVector2D(TargetScreenX + FMath::Cos(A) * Radius, TargetScreenY + FMath::Sin(A) * Radius);
	}
	for (int32 i = 0; i < 4; ++i)
	{
		DrawLine(Pts[i].X, Pts[i].Y, Pts[(i + 1) % 4].X, Pts[(i + 1) % 4].Y, LockColor, 2.0f);
	}

	if (GEngine != nullptr && bCanGrapple)
	{
		UFont* SmallFont = GEngine->GetSmallFont();
		const FString PromptStr = FString::Printf(TEXT("[MB4] GRAPPLE  %.1fm"), DistanceCm / 100.0f);
		float TW = 0.0f;
		float TH = 0.0f;
		GetTextSize(PromptStr, TW, TH, SmallFont);
		const float CardW = TW + 22.0f;
		const float CardH = TH + 10.0f;
		const float CardX = TargetScreenX - CardW * 0.5f;
		const float CardY = TargetScreenY + Radius + 8.0f;
		DrawChamferedPanel(
			CardX,
			CardY,
			CardW,
			CardH,
			5.0f,
			FLinearColor(0.02f, 0.05f, 0.09f, 0.80f),
			LockColor,
			1.3f);
		DrawText(PromptStr, LockColor, TargetScreenX - TW * 0.5f, CardY + 5.0f, SmallFont);
	}
}

void AAscensionHUD::DrawLootPromptCard(float CenterX, float CenterY, const FString& WeaponName, bool bGrapplePromptVisible, float RealTime)
{
	if (GEngine == nullptr)
	{
		return;
	}

	UFont* SmallFont = GEngine->GetSmallFont();
	const FString LootText = FString::Printf(TEXT("[E]  EQUIP %s"), *WeaponName);
	float TW = 0.0f;
	float TH = 0.0f;
	GetTextSize(LootText, TW, TH, SmallFont);

	const float CardW = TW + 28.0f;
	const float CardH = TH + 12.0f;
	const float CardX = CenterX - CardW * 0.5f;
	const float CardY = CenterY + (bGrapplePromptVisible ? 56.0f : 30.0f) + FMath::Sin(RealTime * 5.0f) * 2.0f;
	const FLinearColor Accent(1.0f, 0.86f, 0.28f, 0.96f);

	DrawChamferedPanel(
		CardX,
		CardY,
		CardW,
		CardH,
		6.0f,
		FLinearColor(0.03f, 0.04f, 0.07f, 0.84f),
		Accent,
		1.4f);
	DrawText(LootText, Accent, CenterX - TW * 0.5f, CardY + 6.0f, SmallFont);
}

void AAscensionHUD::DrawParkourTelemetryPod(
	float ClipX,
	float ClipY,
	const AAscensionCharacter* Character,
	const UParkourMovementComponent* ParkourComp,
	float SafeDelta)
{
	if (GEngine == nullptr || Character == nullptr || ParkourComp == nullptr)
	{
		return;
	}

	const float Speed2D = Character->GetCurrentSpeed2D();
	const float TargetRatio = FMath::Clamp(Speed2D / 1600.0f, 0.0f, 1.0f);
	SmoothedSpeedRatio = FMath::FInterpTo(SmoothedSpeedRatio, TargetRatio, SafeDelta, 12.0f);

	// Color shift: Cool White -> Cyan (>900) -> Blazing Orange (>1150)
	FLinearColor SpeedColor(0.88f, 0.95f, 1.0f, 0.95f);
	if (Speed2D > 1150.0f)
	{
		const float HighAlpha = FMath::Clamp((Speed2D - 1150.0f) / 450.0f, 0.0f, 1.0f);
		SpeedColor = FMath::Lerp(FLinearColor(0.18f, 0.94f, 1.0f, 1.0f), FLinearColor(1.0f, 0.48f, 0.12f, 1.0f), HighAlpha);
	}
	else if (Speed2D > 750.0f)
	{
		const float MidAlpha = FMath::Clamp((Speed2D - 750.0f) / 400.0f, 0.0f, 1.0f);
		SpeedColor = FMath::Lerp(FLinearColor(0.88f, 0.95f, 1.0f, 0.95f), FLinearColor(0.18f, 0.94f, 1.0f, 1.0f), MidAlpha);
	}

	FString ActiveStateStr = TEXT("GROUND");
	FLinearColor StateAccent = FLinearColor(0.45f, 0.58f, 0.72f, 0.85f);
	if (ParkourComp->IsGrappling() || ParkourComp->IsGrappleExtending())
	{
		ActiveStateStr = TEXT("GRAPPLE");
		StateAccent = FLinearColor(1.0f, 0.52f, 0.12f, 1.0f);
	}
	else if (ParkourComp->IsWallRunning())
	{
		ActiveStateStr = TEXT("WALL RUN");
		StateAccent = FLinearColor(0.18f, 0.95f, 1.0f, 1.0f);
	}
	else if (ParkourComp->IsWallClimbing())
	{
		ActiveStateStr = TEXT("WALL CLIMB");
		StateAccent = FLinearColor(0.24f, 0.96f, 0.78f, 1.0f);
	}
	else if (ParkourComp->IsSliding())
	{
		ActiveStateStr = TEXT("SLIDE");
		StateAccent = FLinearColor(1.0f, 0.76f, 0.18f, 1.0f);
	}
	else if (ParkourComp->IsFalling())
	{
		ActiveStateStr = TEXT("AIRBORNE");
		StateAccent = FLinearColor(0.55f, 0.85f, 1.0f, 0.92f);
	}
	else if (ParkourComp->IsSprinting() && Speed2D > 400.0f)
	{
		ActiveStateStr = TEXT("SPRINT");
		StateAccent = FLinearColor(0.22f, 0.92f, 0.98f, 0.92f);
	}

	const float PodW = 248.0f;
	const float PodH = 52.0f;
	const float PodX = (ClipX - PodW) * 0.5f;
	const float PodY = ClipY - PodH - 26.0f;

	DrawChamferedPanel(
		PodX,
		PodY,
		PodW,
		PodH,
		9.0f,
		FLinearColor(0.02f, 0.04f, 0.07f, 0.76f),
		FLinearColor(SpeedColor.R, SpeedColor.G, SpeedColor.B, 0.52f),
		1.4f);

	UFont* MedFont = GEngine->GetMediumFont() != nullptr ? GEngine->GetMediumFont() : GEngine->GetSmallFont();
	UFont* SmallFont = GEngine->GetSmallFont();

	// Numeric Speedometer
	const FString SpeedStr = FString::Printf(TEXT("%04d"), FMath::RoundToInt(Speed2D));
	float SpeedW = 0.0f;
	float SpeedH = 0.0f;
	GetTextSize(SpeedStr, SpeedW, SpeedH, MedFont);
	DrawText(SpeedStr, SpeedColor, PodX + 14.0f, PodY + 7.0f, MedFont);
	DrawText(TEXT("UU/S"), FLinearColor(0.62f, 0.72f, 0.82f, 0.85f), PodX + 18.0f + SpeedW, PodY + 11.0f, SmallFont);

	// Active State Pill
	float StateW = 0.0f;
	float StateH = 0.0f;
	GetTextSize(ActiveStateStr, StateW, StateH, SmallFont);
	const float PillW = StateW + 16.0f;
	const float PillX = PodX + PodW - PillW - 34.0f;
	DrawRect(FLinearColor(StateAccent.R, StateAccent.G, StateAccent.B, 0.18f), PillX, PodY + 8.0f, PillW, StateH + 4.0f);
	DrawRect(StateAccent, PillX, PodY + 8.0f, 2.5f, StateH + 4.0f);
	DrawText(ActiveStateStr, StateAccent, PillX + 8.0f, PodY + 10.0f, SmallFont);

	// Double-Jump Diamond Pip (filled cyan when ready, hollow when spent)
	const bool bAirJumpReady = ParkourComp->GetRemainingAirJumps() > 0;
	const FLinearColor PipColor = bAirJumpReady
		? FLinearColor(0.18f, 0.96f, 1.0f, 0.98f)
		: FLinearColor(0.38f, 0.45f, 0.54f, 0.65f);
	DrawDiamondShape(PodX + PodW - 17.0f, PodY + 17.0f, 6.5f, bAirJumpReady, PipColor, 1.5f);

	// Slim Momentum Bar
	const float BarX = PodX + 14.0f;
	const float BarY = PodY + PodH - 13.0f;
	const float BarW = PodW - 28.0f;
	const float BarH = 5.0f;
	DrawRect(FLinearColor(0.10f, 0.14f, 0.20f, 0.85f), BarX, BarY, BarW, BarH);
	if (SmoothedSpeedRatio > 0.005f)
	{
		DrawRect(SpeedColor, BarX, BarY, BarW * SmoothedSpeedRatio, BarH);
	}

	// Wall-Climb Stamina Bar (visible right above telemetry pod while climbing)
	if (ParkourComp->IsWallClimbing())
	{
		const float StaminaFrac = ParkourComp->GetWallClimbStaminaFraction();
		const float ClimbBarW = 160.0f;
		const float ClimbBarX = (ClipX - ClimbBarW) * 0.5f;
		const float ClimbBarY = PodY - 18.0f;
		DrawRect(FLinearColor(0.04f, 0.06f, 0.10f, 0.85f), ClimbBarX - 2.0f, ClimbBarY - 2.0f, ClimbBarW + 4.0f, 9.0f);
		const FLinearColor StaminaColor = FMath::Lerp(FLinearColor(1.0f, 0.32f, 0.18f, 0.95f), FLinearColor(0.22f, 0.96f, 0.78f, 0.95f), StaminaFrac);
		DrawRect(StaminaColor, ClimbBarX, ClimbBarY, ClimbBarW * StaminaFrac, 5.0f);
	}
}

void AAscensionHUD::DrawPlayerVitalityCard(float ClipX, float ClipY, float CurrentHP, float MaxHP, float DeltaTime, float WorldTime)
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
		TrailHoldEndTime = WorldTime + 0.28f;
	}
	LastObservedHealth = ClampedHP;

	if (WorldTime >= TrailHoldEndTime && DisplayedTrailHealth > ClampedHP)
	{
		DisplayedTrailHealth = FMath::FInterpConstantTo(DisplayedTrailHealth, ClampedHP, DeltaTime, ClampedMax * 0.58f);
	}
	else if (DisplayedTrailHealth < ClampedHP)
	{
		DisplayedTrailHealth = ClampedHP;
	}

	const float FillFrac = ClampedHP / ClampedMax;
	const float TrailFrac = FMath::Clamp(DisplayedTrailHealth / ClampedMax, FillFrac, 1.0f);

	FLinearColor FillColor(0.16f, 0.94f, 0.76f, 0.96f);
	if (FillFrac < 0.30f)
	{
		const float Pulse = 0.62f + 0.38f * FMath::Abs(FMath::Sin(WorldTime * 8.5f));
		FillColor = FLinearColor(1.0f, 0.20f, 0.20f, Pulse);
	}
	else if (FillFrac < 0.60f)
	{
		FillColor = FLinearColor(0.98f, 0.78f, 0.18f, 0.96f);
	}

	const float CardW = FMath::Clamp(ClipX * 0.20f, 248.0f, 326.0f);
	const float CardH = 62.0f;
	const float CardX = 28.0f;
	const float CardY = ClipY - CardH - 26.0f;

	DrawChamferedPanel(
		CardX,
		CardY,
		CardW,
		CardH,
		10.0f,
		FLinearColor(0.02f, 0.04f, 0.07f, 0.80f),
		FLinearColor(FillColor.R, FillColor.G, FillColor.B, 0.62f),
		1.5f);

	// Left glowing accent spine
	DrawRect(FillColor, CardX, CardY, 4.0f, CardH - 10.0f);

	if (GEngine != nullptr)
	{
		UFont* LargeFont = GEngine->GetLargeFont() != nullptr ? GEngine->GetLargeFont() : GEngine->GetMediumFont();
		UFont* SmallFont = GEngine->GetSmallFont();

		DrawText(TEXT("VITALITY // INTEGRITY"), FLinearColor(0.62f, 0.74f, 0.86f, 0.85f), CardX + 14.0f, CardY + 8.0f, SmallFont);

		const FString NumStr = FString::Printf(TEXT("%d"), FMath::CeilToInt(ClampedHP));
		float NumW = 0.0f;
		float NumH = 0.0f;
		GetTextSize(NumStr, NumW, NumH, LargeFont);
		DrawText(NumStr, FillColor, CardX + CardW - NumW - 44.0f, CardY + 5.0f, LargeFont);
		DrawText(FString::Printf(TEXT("/%d"), FMath::RoundToInt(ClampedMax)), FLinearColor(0.58f, 0.66f, 0.76f, 0.85f), CardX + CardW - 40.0f, CardY + 11.0f, SmallFont);
	}

	const float BarX = CardX + 14.0f;
	const float BarY = CardY + CardH - 20.0f;
	const float BarW = CardW - 28.0f;
	const float BarH = 11.0f;

	DrawRect(FLinearColor(0.10f, 0.13f, 0.18f, 0.90f), BarX, BarY, BarW, BarH);
	if (TrailFrac > FillFrac + 0.002f)
	{
		DrawRect(FLinearColor(1.0f, 0.62f, 0.22f, 0.85f), BarX, BarY, BarW * TrailFrac, BarH);
	}
	if (FillFrac > 0.0f)
	{
		DrawRect(FillColor, BarX, BarY, BarW * FillFrac, BarH);
	}

	// 10 crisp tactical segment dividers
	for (int32 Seg = 1; Seg < 10; ++Seg)
	{
		const float DivX = BarX + (BarW * static_cast<float>(Seg)) / 10.0f;
		DrawRect(FLinearColor(0.02f, 0.04f, 0.07f, 0.88f), DivX - 0.8f, BarY, 1.6f, BarH);
	}
}

void AAscensionHUD::DrawWeaponAbilityCard(
	float ClipX,
	float ClipY,
	const AAscensionCharacter* Character,
	const UWeaponSwapComponent* WeaponSwapComp,
	float RealTime)
{
	if (GEngine == nullptr || Character == nullptr)
	{
		return;
	}

	const AWeaponBase* Weapon = WeaponSwapComp != nullptr ? WeaponSwapComp->GetCurrentWeapon() : nullptr;
	const UWeaponConfigDataAsset* Config = Weapon != nullptr ? Weapon->GetWeaponConfig() : nullptr;
	const bool bIsReloading = WeaponSwapComp != nullptr && WeaponSwapComp->IsReloading();
	const float ReloadProgress = WeaponSwapComp != nullptr ? WeaponSwapComp->GetReloadProgress() : 0.0f;
	const bool bIsBoostWeapon = Config != nullptr && Config->SelfKnockbackImpulse >= 500.0f;

	const float CardW = FMath::Clamp(ClipX * 0.21f, 262.0f, 340.0f);
	const float CardH = 74.0f;
	const float CardX = ClipX - CardW - 28.0f;
	const float CardY = ClipY - CardH - 26.0f;

	const FLinearColor AccentColor = bIsBoostWeapon
		? FLinearColor(1.0f, 0.56f, 0.14f, 0.95f)
		: FLinearColor(0.20f, 0.92f, 1.0f, 0.95f);

	DrawChamferedPanel(
		CardX,
		CardY,
		CardW,
		CardH,
		10.0f,
		FLinearColor(0.02f, 0.04f, 0.07f, 0.80f),
		FLinearColor(AccentColor.R, AccentColor.G, AccentColor.B, 0.58f),
		1.5f);

	UFont* LargeFont = GEngine->GetLargeFont() != nullptr ? GEngine->GetLargeFont() : GEngine->GetMediumFont();
	UFont* SmallFont = GEngine->GetSmallFont();

	if (Weapon != nullptr && Config != nullptr)
	{
		const FString WeaponTitle = Weapon->GetDisplayName().ToString().ToUpper();
		DrawText(WeaponTitle, FLinearColor(0.92f, 0.96f, 1.0f, 0.96f), CardX + 14.0f, CardY + 8.0f, SmallFont);

		if (bIsBoostWeapon)
		{
			const float Pulse = 0.7f + 0.3f * FMath::Abs(FMath::Sin(RealTime * 5.0f));
			DrawText(TEXT("RECOIL BOOST"), FLinearColor(1.0f, 0.62f, 0.16f, Pulse), CardX + 14.0f, CardY + 23.0f, SmallFont);
		}

		const int32 Mag = Weapon->GetCurrentAmmo();
		const int32 MagMax = FMath::Max(1, Weapon->GetMagazineSize());
		const bool bLowAmmo = !bIsReloading && (Mag <= FMath::Max(1, MagMax / 4));
		const FLinearColor MagColor = (Mag == 0 && !bIsReloading)
			? FLinearColor(1.0f, 0.25f, 0.22f, 1.0f)
			: (bLowAmmo ? FLinearColor(1.0f, 0.74f, 0.18f, 1.0f) : FLinearColor(0.96f, 0.98f, 1.0f, 0.98f));

		const FString MagStr = FString::Printf(TEXT("%02d"), Mag);
		const FString ReserveStr = Config->bInfiniteReserveAmmo
			? TEXT("/ INF")
			: FString::Printf(TEXT("/ %d"), Weapon->GetReserveAmmo());

		float MagW = 0.0f;
		float MagH = 0.0f;
		GetTextSize(MagStr, MagW, MagH, LargeFont);
		float ResW = 0.0f;
		float ResH = 0.0f;
		GetTextSize(ReserveStr, ResW, ResH, SmallFont);

		const float ResX = CardX + CardW - ResW - 14.0f;
		const float MagX = ResX - MagW - 6.0f;
		DrawText(MagStr, MagColor, MagX, CardY + 8.0f, LargeFont);
		DrawText(ReserveStr, FLinearColor(0.62f, 0.72f, 0.82f, 0.88f), ResX, CardY + 14.0f, SmallFont);

		// Reload progress bar right under weapon name
		if (bIsReloading)
		{
			const float RBarX = CardX + 14.0f;
			const float RBarY = CardY + 37.0f;
			const float RBarW = CardW - 28.0f;
			DrawRect(FLinearColor(0.10f, 0.14f, 0.20f, 0.90f), RBarX, RBarY, RBarW, 4.5f);
			DrawRect(FLinearColor(0.22f, 0.95f, 1.0f, 0.98f), RBarX, RBarY, RBarW * ReloadProgress, 4.5f);
		}
	}
	else
	{
		DrawText(TEXT("UNARMED // KATANA READY"), FLinearColor(0.68f, 0.82f, 0.94f, 0.90f), CardX + 14.0f, CardY + 12.0f, SmallFont);
	}

	// Ability & action keycap badges along bottom of weapon card
	const float BadgeY = CardY + CardH - 24.0f;
	const float MeleeReady = Character->GetMeleeReadyFraction();
	DrawKeycapBadge(CardX + 14.0f, BadgeY, TEXT("V"), TEXT("KATANA"), FLinearColor(0.18f, 0.95f, 1.0f, 1.0f), 1.0f, MeleeReady);
	if (Weapon != nullptr)
	{
		DrawKeycapBadge(CardX + 108.0f, BadgeY, TEXT("R"), TEXT("RELOAD"), AccentColor, 0.92f, bIsReloading ? ReloadProgress : 1.0f);
		DrawKeycapBadge(CardX + 196.0f, BadgeY, TEXT("G"), TEXT("THROW"), FLinearColor(1.0f, 0.74f, 0.22f, 1.0f), 0.92f, 1.0f);
	}
}

void AAscensionHUD::DrawTutorialPromptBanner(float ClipX, float ClipY, float RealTime, float SafeDelta)
{
	if (bTutorialPromptDesired)
	{
		const double Elapsed = static_cast<double>(RealTime) - TutorialPromptStartRealTime;
		if (Elapsed > static_cast<double>(TutorialAutoDismissDuration))
		{
			bTutorialPromptDesired = false;
		}
	}

	const float TargetAlpha = bTutorialPromptDesired ? 1.0f : 0.0f;
	TutorialBannerAlpha = FMath::FInterpTo(TutorialBannerAlpha, TargetAlpha, SafeDelta, 9.0f);
	if (TutorialBannerAlpha <= 0.02f || GEngine == nullptr || TutorialTitleText.IsEmpty())
	{
		return;
	}

	UFont* MedFont = GEngine->GetMediumFont() != nullptr ? GEngine->GetMediumFont() : GEngine->GetSmallFont();
	UFont* SmallFont = GEngine->GetSmallFont();

	const FString KeyStr = TutorialKeycapText.ToString().ToUpper();
	const FString TitleStr = TutorialTitleText.ToString().ToUpper();
	const FString SubStr = TutorialSubText.ToString();

	float KeyW = 0.0f, KeyH = 0.0f;
	if (!KeyStr.IsEmpty())
	{
		GetTextSize(KeyStr, KeyW, KeyH, MedFont);
	}
	float TitleW = 0.0f, TitleH = 0.0f;
	GetTextSize(TitleStr, TitleW, TitleH, MedFont);
	float SubW = 0.0f, SubH = 0.0f;
	if (!SubStr.IsEmpty())
	{
		GetTextSize(SubStr, SubW, SubH, SmallFont);
	}

	const float KeyPillW = KeyStr.IsEmpty() ? 0.0f : (KeyW + 22.0f);
	const float TopRowW = KeyPillW + (KeyPillW > 0.0f ? 14.0f : 0.0f) + TitleW;
	const float CardW = FMath::Max(FMath::Max(TopRowW, SubW) + 44.0f, 310.0f);
	const float CardH = TitleH + (SubStr.IsEmpty() ? 22.0f : (SubH + 28.0f));
	const float SlideY = (1.0f - TutorialBannerAlpha) * 14.0f;
	const float CardX = (ClipX - CardW) * 0.5f;
	const float CardY = ClipY - 154.0f - CardH + SlideY;

	const FLinearColor CyanAccent(0.18f, 0.94f, 1.0f, 0.92f * TutorialBannerAlpha);
	DrawChamferedPanel(
		CardX,
		CardY,
		CardW,
		CardH,
		9.0f,
		FLinearColor(0.02f, 0.04f, 0.08f, 0.84f * TutorialBannerAlpha),
		CyanAccent,
		1.5f);

	float CursorX = CardX + (CardW - TopRowW) * 0.5f;
	const float RowY = CardY + 9.0f;
	if (KeyPillW > 0.0f)
	{
		DrawRect(FLinearColor(0.12f, 0.72f, 0.90f, 0.28f * TutorialBannerAlpha), CursorX, RowY - 2.0f, KeyPillW, TitleH + 4.0f);
		DrawRect(CyanAccent, CursorX, RowY + TitleH + 1.0f, KeyPillW, 2.0f);
		DrawText(KeyStr, FLinearColor(0.98f, 1.0f, 1.0f, 0.98f * TutorialBannerAlpha), CursorX + 11.0f, RowY, MedFont);
		CursorX += KeyPillW + 14.0f;
	}
	DrawText(TitleStr, CyanAccent, CursorX, RowY, MedFont);

	if (!SubStr.IsEmpty())
	{
		DrawText(
			SubStr,
			FLinearColor(0.78f, 0.86f, 0.94f, 0.90f * TutorialBannerAlpha),
			CardX + (CardW - SubW) * 0.5f,
			RowY + TitleH + 6.0f,
			SmallFont);
	}
}

void AAscensionHUD::DrawZoneCheckpointToast(float ClipX, float RealTime)
{
	if (CheckpointMessage.IsEmpty() || GEngine == nullptr)
	{
		return;
	}

	const double Elapsed = static_cast<double>(RealTime) - CheckpointNotificationStartRealTime;
	if (Elapsed < 0.0 || Elapsed >= static_cast<double>(CheckpointNotificationDuration))
	{
		return;
	}

	const float Norm = FMath::Clamp(static_cast<float>(Elapsed) / CheckpointNotificationDuration, 0.0f, 1.0f);
	float Alpha = 1.0f;
	if (Norm < 0.14f)
	{
		Alpha = FMath::InterpEaseOut(0.0f, 1.0f, Norm / 0.14f, 2.2f);
	}
	else if (Norm > 0.74f)
	{
		Alpha = 1.0f - FMath::InterpEaseIn(0.0f, 1.0f, (Norm - 0.74f) / 0.26f, 2.0f);
	}

	UFont* NotifyFont = GEngine->GetMediumFont() != nullptr ? GEngine->GetMediumFont() : GEngine->GetSmallFont();
	const FString NotifyStr = CheckpointMessage.ToString().ToUpper();
	float NotifyW = 0.0f;
	float NotifyH = 0.0f;
	GetTextSize(NotifyStr, NotifyW, NotifyH, NotifyFont);

	const float BoxW = FMath::Max(NotifyW + 44.0f, 260.0f);
	const float BoxH = NotifyH + 16.0f;
	const float SlideOffset = (1.0f - Alpha) * -14.0f;
	const float BoxX = (ClipX - BoxW) * 0.5f;
	const float BoxY = (TrackedBossActor.IsValid() ? 98.0f : 34.0f) + SlideOffset;

	const FLinearColor Accent(0.22f, 0.96f, 0.84f, 0.95f * Alpha);
	DrawChamferedPanel(
		BoxX,
		BoxY,
		BoxW,
		BoxH,
		8.0f,
		FLinearColor(0.02f, 0.04f, 0.08f, 0.80f * Alpha),
		Accent,
		1.4f);
	DrawText(NotifyStr, Accent, (ClipX - NotifyW) * 0.5f, BoxY + (BoxH - NotifyH) * 0.5f, NotifyFont);
}

void AAscensionHUD::DrawBossHealthBar(float ClipX, float SafeDelta, float RealTime)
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

	const AAscensionBossBase* BossActor = Cast<AAscensionBossBase>(TrackedBossActor.Get());
	const bool bBossInvuln = BossActor != nullptr
		&& (BossActor->IsInvulnerable() || BossActor->GetBossState() == EBossState::PhaseTransition);

	if (BossLastObservedHP < 0.0f || BossCurrentHP > BossLastObservedHP)
	{
		BossDisplayedTrailHP = BossCurrentHP;
		BossTrailHoldEndTime = RealTime;
	}
	else if (BossCurrentHP < BossLastObservedHP)
	{
		if (BossDisplayedTrailHP < BossLastObservedHP)
		{
			BossDisplayedTrailHP = BossLastObservedHP;
		}
		BossTrailHoldEndTime = RealTime + 0.28f;
	}
	BossLastObservedHP = BossCurrentHP;

	if (RealTime >= BossTrailHoldEndTime && BossDisplayedTrailHP > BossCurrentHP)
	{
		BossDisplayedTrailHP = FMath::FInterpConstantTo(BossDisplayedTrailHP, BossCurrentHP, SafeDelta, BossMaxHP * 0.35f);
	}

	const float BarWidth = FMath::Clamp(ClipX * 0.46f, 420.0f, 740.0f);
	const float BarHeight = 16.0f;
	const float FrameW = BarWidth + 24.0f;
	const float FrameH = 54.0f;
	const float FrameX = (ClipX - FrameW) * 0.5f;
	const float FrameY = 20.0f - 14.0f * (1.0f - RevealAlpha);
	const float BarX = FrameX + 12.0f;
	const float BarY = FrameY + FrameH - BarHeight - 10.0f;

	const float FillFrac = FMath::Clamp(BossCurrentHP / FMath::Max(1.0f, BossMaxHP), 0.0f, 1.0f);
	const float TrailFrac = FMath::Clamp(BossDisplayedTrailHP / FMath::Max(1.0f, BossMaxHP), FillFrac, 1.0f);

	FLinearColor BorderColor = BossPhase >= 2
		? FLinearColor(1.0f, 0.42f, 0.14f, 0.85f * RevealAlpha)
		: FLinearColor(0.95f, 0.22f, 0.28f, 0.80f * RevealAlpha);
	if (bBossInvuln)
	{
		const float Shimmer = 0.55f + 0.45f * FMath::Abs(FMath::Sin(RealTime * 11.0f));
		BorderColor = FLinearColor(0.88f, 0.94f, 1.0f, Shimmer * RevealAlpha);
	}

	DrawChamferedPanel(
		FrameX,
		FrameY,
		FrameW,
		FrameH,
		10.0f,
		FLinearColor(0.02f, 0.02f, 0.04f, 0.86f * RevealAlpha),
		BorderColor,
		bBossInvuln ? 2.2f : 1.6f);

	DrawRect(FLinearColor(0.11f, 0.10f, 0.14f, 0.92f * RevealAlpha), BarX, BarY, BarWidth, BarHeight);

	if (TrailFrac > FillFrac + 0.002f)
	{
		DrawRect(FLinearColor(1.0f, 0.78f, 0.28f, 0.85f * RevealAlpha), BarX, BarY, BarWidth * TrailFrac, BarHeight);
	}

	const FLinearColor BossColor = BossPhase >= 2
		? FLinearColor(1.0f, 0.36f, 0.10f, 0.96f * RevealAlpha)
		: FLinearColor(0.92f, 0.16f, 0.24f, 0.96f * RevealAlpha);
	if (FillFrac > 0.0f)
	{
		DrawRect(BossColor, BarX, BarY, BarWidth * FillFrac, BarHeight);
	}

	// Sharp 50% Phase 2 threshold notch
	const float ThresholdX = BarX + BarWidth * BossPhase2ThresholdPct;
	DrawRect(FLinearColor(1.0f, 0.94f, 0.62f, 0.98f * RevealAlpha), ThresholdX - 1.2f, BarY - 3.0f, 2.4f, BarHeight + 6.0f);

	if (GEngine != nullptr)
	{
		UFont* TitleFont = GEngine->GetMediumFont() != nullptr ? GEngine->GetMediumFont() : GEngine->GetSmallFont();
		UFont* SmallFont = GEngine->GetSmallFont();

		const FString NameStr = TrackedBossName.ToString().ToUpper();
		DrawText(NameStr, FLinearColor(1.0f, 0.94f, 0.90f, 0.98f * RevealAlpha), BarX, FrameY + 7.0f, TitleFont);

		const FString PhaseBadge = FString::Printf(TEXT("PHASE %d"), BossPhase);
		float PhaseW = 0.0f, PhaseH = 0.0f;
		GetTextSize(PhaseBadge, PhaseW, PhaseH, SmallFont);
		const float BadgeX = BarX + BarWidth - PhaseW - 14.0f;
		DrawRect(FLinearColor(BossColor.R, BossColor.G, BossColor.B, 0.25f * RevealAlpha), BadgeX - 6.0f, FrameY + 7.0f, PhaseW + 12.0f, PhaseH + 4.0f);
		DrawText(PhaseBadge, BossColor, BadgeX, FrameY + 9.0f, SmallFont);

		if (!TrackedBossStatusText.IsEmpty())
		{
			const FString StatusStr = TrackedBossStatusText.ToString().ToUpper();
			float SW = 0.0f, SH = 0.0f;
			GetTextSize(StatusStr, SW, SH, SmallFont);
			DrawText(StatusStr, FLinearColor(1.0f, 0.76f, 0.36f, 0.92f * RevealAlpha), (ClipX - SW) * 0.5f, FrameY + 9.0f, SmallFont);
		}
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

	const FLinearColor LetterboxColor(0.0f, 0.0f, 0.0f, 0.99f);
	DrawRect(LetterboxColor, 0.0f, 0.0f, ClipX, BarHeight);
	DrawRect(LetterboxColor, 0.0f, ClipY - BarHeight, ClipX, BarHeight);

	const FLinearColor AccentLineColor(1.0f, 0.38f, 0.12f, 0.78f * EasedBar);
	DrawRect(AccentLineColor, 0.0f, BarHeight - 2.0f, ClipX, 2.0f);
	DrawRect(AccentLineColor, 0.0f, ClipY - BarHeight, ClipX, 2.0f);

	if (GEngine != nullptr && !CinematicTitleText.IsEmpty())
	{
		const float FadeInAlpha = FMath::Clamp((CinematicRevealElapsed - 0.45f) / 0.42f, 0.0f, 1.0f);
		const float CardAlpha = FadeInAlpha * EasedBar;
		if (CardAlpha > 0.02f)
		{
			UFont* TitleFont = GEngine->GetLargeFont() != nullptr ? GEngine->GetLargeFont() : GEngine->GetMediumFont();
			UFont* SubtitleFont = GEngine->GetSmallFont() != nullptr ? GEngine->GetSmallFont() : TitleFont;

			const FString TitleStr = CinematicTitleText.ToString().ToUpper();
			const FString SubtitleStr = CinematicSubtitleText.IsEmpty() ? FString() : CinematicSubtitleText.ToString().ToUpper();

			float TitleW = 0.0f, TitleH = 0.0f;
			GetTextSize(TitleStr, TitleW, TitleH, TitleFont);
			float SubW = 0.0f, SubH = 0.0f;
			if (!SubtitleStr.IsEmpty())
			{
				GetTextSize(SubtitleStr, SubW, SubH, SubtitleFont);
			}

			const float SlideOffset = (1.0f - FadeInAlpha) * 18.0f;
			const float PlateW = FMath::Max(FMath::Max(TitleW, SubW) + 120.0f, 480.0f);
			const float PlateH = TitleH + (SubtitleStr.IsEmpty() ? 26.0f : (SubH + 40.0f));
			const float PlateX = (ClipX - PlateW) * 0.5f;
			const float PlateY = (ClipY - ClipY * 0.125f) - PlateH - 28.0f + SlideOffset;

			DrawChamferedPanel(
				PlateX,
				PlateY,
				PlateW,
				PlateH,
				12.0f,
				FLinearColor(0.02f, 0.02f, 0.05f, 0.80f * CardAlpha),
				FLinearColor(1.0f, 0.44f, 0.14f, 0.90f * CardAlpha),
				1.6f);

			DrawText(
				TitleStr,
				FLinearColor(1.0f, 0.94f, 0.86f, 0.99f * CardAlpha),
				(ClipX - TitleW) * 0.5f,
				PlateY + 10.0f,
				TitleFont);

			// Animated thin glowing divider rule expanding from center
			const float RuleW = (PlateW - 72.0f) * FMath::InterpEaseOut(0.0f, 1.0f, FadeInAlpha, 2.2f);
			DrawRect(
				FLinearColor(1.0f, 0.52f, 0.16f, 0.92f * CardAlpha),
				(ClipX - RuleW) * 0.5f,
				PlateY + 14.0f + TitleH,
				RuleW,
				1.8f);

			if (!SubtitleStr.IsEmpty())
			{
				DrawText(
					SubtitleStr,
					FLinearColor(1.0f, 0.60f, 0.26f, 0.94f * CardAlpha),
					(ClipX - SubW) * 0.5f,
					PlateY + 20.0f + TitleH,
					SubtitleFont);
			}
		}
	}

	if (GEngine != nullptr && bCinematicRevealActive && CinematicRevealElapsed >= 0.60f)
	{
		const float SkipAlpha = FMath::Clamp((CinematicRevealElapsed - 0.60f) / 0.25f, 0.0f, 1.0f) * EasedBar;
		UFont* HintFont = GEngine->GetSmallFont();
		const FString SkipStr = TEXT("[SPACE] SKIP");
		float SkipW = 0.0f, SkipH = 0.0f;
		GetTextSize(SkipStr, SkipW, SkipH, HintFont);
		DrawText(
			SkipStr,
			FLinearColor(0.78f, 0.82f, 0.88f, 0.78f * SkipAlpha),
			ClipX - SkipW - 38.0f,
			ClipY - BarHeight * 0.5f - SkipH * 0.5f,
			HintFont);
	}
}

void AAscensionHUD::DrawDeathOverlay(float ClipX, float ClipY, float RealTime)
{
	if (GEngine == nullptr)
	{
		return;
	}

	DrawRect(FLinearColor(0.12f, 0.01f, 0.02f, 0.36f), 0.0f, 0.0f, ClipX, ClipY);

	UFont* LargeFont = GEngine->GetLargeFont() != nullptr ? GEngine->GetLargeFont() : GEngine->GetMediumFont();
	UFont* SmallFont = GEngine->GetSmallFont();

	const FString Title = TEXT("YOU DIED");
	const FString Sub = TEXT("RECONSTRUCTING AT CHECKPOINT...   PRESS [R] FOR INSTANT RESPAWN");

	float TW = 0.0f, TH = 0.0f;
	GetTextSize(Title, TW, TH, LargeFont);
	float SW = 0.0f, SH = 0.0f;
	GetTextSize(Sub, SW, SH, SmallFont);

	const float CardW = FMath::Max(FMath::Max(TW, SW) + 72.0f, 460.0f);
	const float CardH = TH + SH + 44.0f;
	const float CardX = (ClipX - CardW) * 0.5f;
	const float CardY = ClipY * 0.38f - CardH * 0.5f;
	const FLinearColor RedAccent(1.0f, 0.24f, 0.22f, 0.96f);

	DrawChamferedPanel(
		CardX,
		CardY,
		CardW,
		CardH,
		12.0f,
		FLinearColor(0.02f, 0.02f, 0.04f, 0.88f),
		RedAccent,
		1.8f);

	DrawText(Title, RedAccent, (ClipX - TW) * 0.5f, CardY + 12.0f, LargeFont);
	DrawText(Sub, FLinearColor(0.92f, 0.86f, 0.86f, 0.92f), (ClipX - SW) * 0.5f, CardY + 22.0f + TH, SmallFont);
}

void AAscensionHUD::DrawDemoCompleteStatsOverlay(float ClipX, float ClipY, const AAscensionCharacter* Character, float RealTime)
{
	if (GEngine == nullptr)
	{
		return;
	}

	DrawRect(FLinearColor(0.01f, 0.03f, 0.06f, 0.52f), 0.0f, 0.0f, ClipX, ClipY);

	UFont* LargeFont = GEngine->GetLargeFont() != nullptr ? GEngine->GetLargeFont() : GEngine->GetMediumFont();
	UFont* MedFont = GEngine->GetMediumFont() != nullptr ? GEngine->GetMediumFont() : GEngine->GetSmallFont();
	UFont* SmallFont = GEngine->GetSmallFont();

	const float ClearSecs = Character != nullptr ? Character->GetRunElapsedSeconds() : 0.0f;
	const int32 Mins = FMath::FloorToInt(ClearSecs / 60.0f);
	const float RemSecs = ClearSecs - static_cast<float>(Mins) * 60.0f;
	const float PeakSpeed = Character != nullptr ? Character->GetPeakSpeedCmS() : 0.0f;
	const int32 Crits = Character != nullptr ? Character->GetWeakPointCritsCount() : 0;
	const int32 Drones = Character != nullptr ? Character->GetDronesShatteredCount() : 0;
	const int32 Deaths = Character != nullptr ? Character->GetDeathsCount() : 0;

	const float CardW = 480.0f;
	const float CardH = 264.0f;
	const float CardX = (ClipX - CardW) * 0.5f;
	const float CardY = (ClipY - CardH) * 0.44f;
	const FLinearColor VictoryAccent(0.22f, 0.96f, 0.78f, 0.98f);

	DrawChamferedPanel(
		CardX,
		CardY,
		CardW,
		CardH,
		14.0f,
		FLinearColor(0.02f, 0.04f, 0.08f, 0.90f),
		VictoryAccent,
		2.0f);

	const FString Header = TEXT("DEMO COMPLETE // AEGIS NEUTRALIZED");
	float HW = 0.0f, HH = 0.0f;
	GetTextSize(Header, HW, HH, LargeFont);
	DrawText(Header, VictoryAccent, (ClipX - HW) * 0.5f, CardY + 16.0f, LargeFont);
	DrawRect(FLinearColor(0.22f, 0.96f, 0.78f, 0.55f), CardX + 28.0f, CardY + 24.0f + HH, CardW - 56.0f, 1.5f);

	auto DrawStatRow = [&](int32 RowIndex, const FString& Label, const FString& Value, const FLinearColor& ValColor)
	{
		const float RowY = CardY + 42.0f + HH + RowIndex * 28.0f;
		DrawText(Label, FLinearColor(0.68f, 0.78f, 0.88f, 0.92f), CardX + 36.0f, RowY, MedFont);
		float VW = 0.0f, VH = 0.0f;
		GetTextSize(Value, VW, VH, MedFont);
		DrawText(Value, ValColor, CardX + CardW - VW - 36.0f, RowY, MedFont);
	};

	DrawStatRow(0, TEXT("CLEAR TIME"), FString::Printf(TEXT("%02d:%05.2f"), Mins, RemSecs), FLinearColor(0.95f, 0.98f, 1.0f, 1.0f));
	DrawStatRow(1, TEXT("PEAK MOMENTUM"), FString::Printf(TEXT("%d UU/S"), FMath::RoundToInt(PeakSpeed)), FLinearColor(0.20f, 0.94f, 1.0f, 1.0f));
	DrawStatRow(2, TEXT("WEAK-POINT CRITS"), FString::Printf(TEXT("%d"), Crits), FLinearColor(1.0f, 0.76f, 0.18f, 1.0f));
	DrawStatRow(3, TEXT("DRONES SHATTERED"), FString::Printf(TEXT("%d"), Drones), FLinearColor(1.0f, 0.56f, 0.16f, 1.0f));
	DrawStatRow(4, TEXT("DEATHS"), FString::Printf(TEXT("%d"), Deaths), Deaths == 0 ? VictoryAccent : FLinearColor(1.0f, 0.36f, 0.32f, 1.0f));

	const float Pulse = 0.65f + 0.35f * FMath::Abs(FMath::Sin(RealTime * 4.5f));
	const FString ReplayStr = TEXT("PRESS [R] TO REPLAY DEMO");
	float RW = 0.0f, RH = 0.0f;
	GetTextSize(ReplayStr, RW, RH, SmallFont);
	DrawText(ReplayStr, FLinearColor(0.24f, 0.98f, 0.82f, Pulse), (ClipX - RW) * 0.5f, CardY + CardH - 30.0f, SmallFont);
}
