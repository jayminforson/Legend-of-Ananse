// Legend of Ananse

#include "AnanseHUDWidget.h"
#include "AnanseAttributeSet.h"
#include "AnanseCharacter.h"
#include "AnanseEnemyBase.h"
#include "AnanseGA_Twist.h"
#include "AnanseGraveKeeper.h"
#include "AnanseHungryGhost.h"
#include "AnanseStoryFigure.h"
#include "AnansePalmBranch.h"
#include "AnanseSettings.h"
#include "AnanseUIArt.h"
#include "AnanseFeedback.h"
#include "AnanseSilkAnchor.h"
#include "AnanseSilkLever.h"
#include "AnanseGate.h"
#include "AnanseExplosivePot.h"
#include "AnanseShrine.h"
#include "AnanseTrainingDummy.h"
#include "AnanseHungryGhost.h"
#include "HAL/IConsoleManager.h"
#include "AnansePlayerController.h"
#include "AnanseGameplayTags.h"
#include "AnanseLockOnComponent.h"
#include "AnanseLockOnTarget.h"
#include "AnanseStaffComponent.h"
#include "AbilitySystemComponent.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "EngineUtils.h"
#include "Fonts/SlateFontInfo.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

bool UAnanseHUDWidget::bShowAllComposure = false;

static TAutoConsoleVariable<int32> CVarAnanseShowLabels(TEXT("Ananse.ShowLabels"), 1, TEXT("1 = floating name labels over enemies and interactables"));

/** Short name for the label over an actor (empty = no label) */
static FString LabelFor(const AActor* Actor)
{
	if (const AAnanseEnemyBase* E = Cast<AAnanseEnemyBase>(Actor)) { if (!E->DisplayName.IsEmpty()) { return E->DisplayName.ToString(); } }
	if (Cast<AAnanseHungryGhost>(Actor)) { return TEXT("Hungry Ghost"); }
	if (Cast<AAnansePalmBranch>(Actor)) { return TEXT("Fallen Palm Branch"); }
	if (const AAnanseStoryFigure* F = Cast<AAnanseStoryFigure>(Actor)) { return F->GetDisplayName().ToString(); }
	if (Cast<AAnanseTrainingDummy>(Actor)) { return TEXT("Training Post"); }
	if (const AAnanseSilkAnchor* A = Cast<AAnanseSilkAnchor>(Actor)) { return A->bEnabled ? TEXT("Gold Silk Anchor - L1 / F to zip") : FString(); }
	if (const AAnanseSilkLever* L = Cast<AAnanseSilkLever>(Actor)) { return L->IsPulled() ? TEXT("Lever (pulled)") : TEXT("Lever - pull (L1 / F)"); }
	if (const AAnanseGate* G = Cast<AAnanseGate>(Actor)) { return G->IsOpen() ? FString() : TEXT("Gate (shut)"); }
	if (const AAnanseExplosivePot* P = Cast<AAnanseExplosivePot>(Actor)) { return P->HasExploded() ? FString() : TEXT("Explosive Pot"); }
	if (const AAnanseShrine* S = Cast<AAnanseShrine>(Actor)) { return S->IsActiveCheckpoint() ? TEXT("Shrine (checkpoint)") : TEXT("Shrine"); }
	return FString();
}

namespace AnanseHUD
{
	const FLinearColor Panel(0.f, 0.f, 0.f, 0.45f);
	const FLinearColor HealthColor(0.75f, 0.12f, 0.1f);
	const FLinearColor WakeColor(0.45f, 0.2f, 0.85f);
	const FLinearColor ComposureColor(0.85f, 0.85f, 0.9f);
	const FLinearColor BrokenColor(1.f, 0.75f, 0.05f);
	const FLinearColor Text(0.95f, 0.93f, 0.88f);
	const FLinearColor Accent(1.f, 0.82f, 0.3f);

	static const FSlateBrush* White() { return FCoreStyle::Get().GetBrush("WhiteBrush"); }

	static void Box(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color)
	{
		FSlateDrawElement::MakeBox(Out, Layer, Geo.ToPaintGeometry(FVector2f(Size), FSlateLayoutTransform(FVector2f(Pos))), White(), ESlateDrawEffect::None, Color);
	}

	static void Label(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FVector2D& Pos, const FString& Str, int32 Size, const FLinearColor& Color)
	{
		const FSlateFontInfo Font = AnanseUIArt::BodyFont(Size + 2);
		FSlateDrawElement::MakeText(Out, Layer, Geo.ToPaintGeometry(FVector2f(600.f, Size * 2.f), FSlateLayoutTransform(FVector2f(Pos))), Str, Font, ESlateDrawEffect::None, Color);
	}

	static void Bar(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FVector2D& Pos, const FVector2D& Size, float Fraction, const FLinearColor& Color)
	{
		Box(Out, Layer, Geo, Pos - FVector2D(2.f), Size + FVector2D(4.f), FLinearColor(0.f, 0.f, 0.f, 0.6f));
		Box(Out, Layer + 1, Geo, Pos, FVector2D(Size.X * FMath::Clamp(Fraction, 0.f, 1.f), Size.Y), Color);
	}

	static void Frame(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FVector2D& Center, float Half, float Thick, const FLinearColor& Color)
	{
		Box(Out, Layer, Geo, Center + FVector2D(-Half, -Half), FVector2D(Half * 2.f, Thick), Color);
		Box(Out, Layer, Geo, Center + FVector2D(-Half, Half - Thick), FVector2D(Half * 2.f, Thick), Color);
		Box(Out, Layer, Geo, Center + FVector2D(-Half, -Half), FVector2D(Thick, Half * 2.f), Color);
		Box(Out, Layer, Geo, Center + FVector2D(Half - Thick, -Half), FVector2D(Thick, Half * 2.f), Color);
	}

	/** An arc round a centre, clockwise from the top, for a share 0..1 (orb meters) */
	static void DrawArc(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FVector2D& Centre, float Radius, float Share, float Thickness, const FLinearColor& Color)
	{
		Share = FMath::Clamp(Share, 0.f, 1.f);
		if (Share <= 0.001f)
		{
			return;
		}
		TArray<FVector2f> Points;
		const int32 Steps = FMath::Max(2, FMath::CeilToInt(48 * Share));
		for (int32 i = 0; i <= Steps; ++i)
		{
			const float A = -HALF_PI + TWO_PI * Share * i / Steps;
			Points.Add(FVector2f(Centre + FVector2D(FMath::Cos(A), FMath::Sin(A)) * Radius));
		}
		FSlateDrawElement::MakeLines(Out, Layer, Geo.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true, Thickness);
	}

	/** The Sunsum bar: dark channel, fill up to Share (tinted), then the frame on top */
	static void DrawSunsumBar(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FVector2D& Pos, const FVector2D& Size, float Share, const FLinearColor& FillTint)
	{
		const FSlateBrush* Back = AnanseUIArt::Image(TEXT("T_UI_SunsumBack"));
		const FSlateBrush* Fill = AnanseUIArt::Image(TEXT("T_UI_SunsumFill"));
		const FSlateBrush* Frame = AnanseUIArt::Image(TEXT("T_UI_SunsumFrame"));
		auto Geom = [&Geo](const FVector2D& P, const FVector2D& S) { return Geo.ToPaintGeometry(FVector2f(S), FSlateLayoutTransform(FVector2f(P))); };
		if (Back) { FSlateDrawElement::MakeBox(Out, Layer, Geom(Pos, Size), Back); }
		if (Fill)
		{
			// The fill is cut at the share of the channel (the left part of the texture stays whole)
			const float U = AnanseUIArt::SunsumChannelStart + (AnanseUIArt::SunsumChannelEnd - AnanseUIArt::SunsumChannelStart) * FMath::Clamp(Share, 0.f, 1.f);
			FSlateBrush Part = *Fill;
			Part.SetUVRegion(FBox2f(FVector2f(0.f, 0.f), FVector2f(U, 1.f)));
			FSlateDrawElement::MakeBox(Out, Layer + 1, Geom(Pos, FVector2D(Size.X * U, Size.Y)), &Part, ESlateDrawEffect::None, FillTint);
		}
		if (Frame) { FSlateDrawElement::MakeBox(Out, Layer + 2, Geom(Pos, Size), Frame); }
	}

	static float Attr(const UAbilitySystemComponent* ASC, const FGameplayAttribute& A)
	{
		return ASC ? ASC->GetNumericAttribute(A) : 0.f;
	}
}

double UAnanseHUDWidget::GLastTwistPromptTime = -1.0;

AAnanseCharacter* UAnanseHUDWidget::GetAnanse() const
{
	const APlayerController* PC = GetOwningPlayer();
	return PC ? Cast<AAnanseCharacter>(PC->GetPawn()) : nullptr;
}

FString UAnanseHUDWidget::GetTwistPromptText() const
{
	const AAnanseCharacter* Ananse = GetAnanse();
	if (!Ananse || !UAnanseGA_Twist::FindTwistTarget(Ananse))
	{
		return FString();
	}
	const AAnansePlayerController* PC = Cast<AAnansePlayerController>(GetOwningPlayer());
	return (PC && PC->WasLastInputGamepad()) ? TEXT("[TRIANGLE]  TWIST") : TEXT("[V]  TWIST");
}

int32 UAnanseHUDWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& Out, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	using namespace AnanseHUD;
	int32 Layer = Super::NativePaint(Args, Geo, MyCullingRect, Out, LayerId, InWidgetStyle, bParentEnabled);

	AAnanseCharacter* Ananse = GetAnanse();
	APlayerController* PC = GetOwningPlayer();
	if (!Ananse || !PC)
	{
		return Layer;
	}
	const UAbilitySystemComponent* ASC = Ananse->GetAbilitySystemComponent();
	const FVector2D ScreenSize = Geo.GetLocalSize();

	// --- Vitals (top left), in the art direction's style: the Sunsum (Health) bar, then the Adwene
	//     orb (a calm mind: Slip readiness) and the Honhom orb (spirit: Odomankoma's Wake) ---
	const float Health = Attr(ASC, UAnanseAttributeSet::GetHealthAttribute());
	const float MaxHealth = FMath::Max(1.f, Attr(ASC, UAnanseAttributeSet::GetMaxHealthAttribute()));
	const float Wake = Attr(ASC, UAnanseAttributeSet::GetWakeAttribute());
	const float MaxWake = FMath::Max(1.f, Attr(ASC, UAnanseAttributeSet::GetMaxWakeAttribute()));
	float SlipLeft = 0.f;
	if (ASC)
	{
		const TArray<float> Remaining = ASC->GetActiveEffectsTimeRemaining(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(AnanseGameplayTags::Cooldown_Slip)));
		for (float R : Remaining) { SlipLeft = FMath::Max(SlipLeft, R); }
	}
	const UAnanseStaffComponent* Staff = Ananse->GetStaffComponent();
	const bool bStaffIn = !Staff || Staff->HasStaffInHand();
	const FVector2D P(24.f, 24.f);
	if (AnanseUIArt::Image(TEXT("T_UI_SunsumFrame")))
	{
		const FVector2D BarSize(400.f, 400.f / AnanseUIArt::SunsumAspect);
		const FVector2D BarPos(10.f, 6.f);
		auto Paint = [&](int32 L, const FSlateBrush* B, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Tint = FLinearColor::White)
		{
			if (B) { FSlateDrawElement::MakeBox(Out, L, Geo.ToPaintGeometry(FVector2f(Size), FSlateLayoutTransform(FVector2f(Pos))), B, ESlateDrawEffect::None, Tint); }
		};
		DrawSunsumBar(Out, Layer, Geo, BarPos, BarSize, Health / MaxHealth, FLinearColor::White);
		Label(Out, Layer + 4, Geo, BarPos + FVector2D(BarSize.X * 0.5f + 34.f, BarSize.Y * 0.16f), FString::Printf(TEXT("%.0f"), Health), 10, AnanseUIArt::Gold);

		// The two orbs side by side under the bar (stacked they would cover the path ahead)
		const float Orb = 74.f;
		const FVector2D AdwenePos(BarPos.X + 64.f, BarPos.Y + BarSize.Y - 18.f);
		const FVector2D HonhomPos(AdwenePos.X + Orb + 26.f, AdwenePos.Y);
		const bool bSlipReady = SlipLeft <= 0.f;
		Paint(Layer + 1, AnanseUIArt::Image(TEXT("T_UI_OrbAdwene")), AdwenePos, FVector2D(Orb), bSlipReady ? FLinearColor::White : FLinearColor(0.45f, 0.5f, 0.5f));
		Paint(Layer + 1, AnanseUIArt::Image(TEXT("T_UI_OrbHonhom")), HonhomPos, FVector2D(Orb), FLinearColor(0.55f + 0.45f * Wake / MaxWake, 0.55f + 0.45f * Wake / MaxWake, 0.55f + 0.45f * Wake / MaxWake));
		const float SlipShare = bSlipReady ? 1.f : FMath::Clamp(1.f - SlipLeft / 1.2f, 0.f, 1.f);
		DrawArc(Out, Layer + 2, Geo, AdwenePos + FVector2D(Orb * 0.5f), Orb * 0.36f, SlipShare, 3.f, FLinearColor(0.45f, 0.95f, 0.85f, bSlipReady ? 0.55f : 0.9f));
		DrawArc(Out, Layer + 2, Geo, HonhomPos + FVector2D(Orb * 0.5f), Orb * 0.35f, Wake / MaxWake, 4.f, FLinearColor(0.78f, 0.42f, 1.f));
		Paint(Layer + 3, AnanseUIArt::Image(TEXT("T_UI_OrbFrame")), AdwenePos, FVector2D(Orb));
		Paint(Layer + 3, AnanseUIArt::Image(TEXT("T_UI_OrbFrame")), HonhomPos, FVector2D(Orb));
		Paint(Layer + 4, AnanseUIArt::Image(TEXT("T_UI_BadgeDrum")), AdwenePos + FVector2D(Orb * 0.66f), FVector2D(26.f));
		Paint(Layer + 4, AnanseUIArt::Image(TEXT("T_UI_BadgeSpider")), HonhomPos + FVector2D(Orb * 0.66f), FVector2D(26.f));
		Label(Out, Layer + 4, Geo, AdwenePos + FVector2D(10.f, Orb + 4.f), bSlipReady ? TEXT("Adwene") : FString::Printf(TEXT("Slip %.1fs"), SlipLeft), 9, bSlipReady ? AnanseUIArt::Teal : Text);
		Label(Out, Layer + 4, Geo, HonhomPos + FVector2D(10.f, Orb + 4.f), TEXT("Honhom"), 9, AnanseUIArt::Violet);
		if (!bStaffIn)
		{
			Label(Out, Layer + 4, Geo, AdwenePos + FVector2D(0.f, Orb + 22.f), TEXT("Staff thrown - R1 / R to recall"), 10, Accent);
		}
		if (Ananse->IsGodMode())
		{
			Label(Out, Layer + 4, Geo, AdwenePos + FVector2D(0.f, Orb + 40.f), TEXT("GOD MODE"), 10, Accent);
		}
	}
	else
	{
		// No UI art (textures missing): the plain panel
		Box(Out, Layer, Geo, P, FVector2D(300.f, 150.f), Panel);
		Label(Out, Layer + 2, Geo, P + FVector2D(12.f, 8.f), TEXT("ANANSE"), 13, Accent);
		Bar(Out, Layer + 1, Geo, P + FVector2D(12.f, 34.f), FVector2D(200.f, 12.f), Health / MaxHealth, HealthColor);
		Label(Out, Layer + 2, Geo, P + FVector2D(220.f, 30.f), FString::Printf(TEXT("%.0f"), Health), 10, Text);
		Bar(Out, Layer + 1, Geo, P + FVector2D(12.f, 58.f), FVector2D(200.f, 8.f), Wake / MaxWake, WakeColor);
		Label(Out, Layer + 2, Geo, P + FVector2D(220.f, 52.f), TEXT("Wake"), 9, Text);
		Label(Out, Layer + 2, Geo, P + FVector2D(12.f, 80.f), SlipLeft > 0.f ? FString::Printf(TEXT("Slip: %.1fs"), SlipLeft) : FString(TEXT("Slip: ready")), 11, Text);
		Label(Out, Layer + 2, Geo, P + FVector2D(12.f, 102.f), bStaffIn ? TEXT("Staff: in hand") : TEXT("Staff: thrown  [R] recall"), 11, bStaffIn ? Text : Accent);
		if (Ananse->IsGodMode())
		{
			Label(Out, Layer + 2, Geo, P + FVector2D(12.f, 124.f), TEXT("GOD MODE"), 10, Accent);
		}
	}

	// --- Enemy Composure bars (debug) ---
	auto DrawComposureOver = [&](AAnanseEnemyBase* Enemy, float Width)
	{
		FVector2D Pos;
		if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, Enemy->GetActorLocation() + FVector(0.f, 0.f, 130.f), Pos, false))
		{
			return;
		}
		const UAbilitySystemComponent* EASC = Enemy->GetAbilitySystemComponent();
		const float C = Attr(EASC, UAnanseAttributeSet::GetComposureAttribute());
		const float MaxC = FMath::Max(1.f, Attr(EASC, UAnanseAttributeSet::GetMaxComposureAttribute()));
		Bar(Out, Layer + 3, Geo, Pos - FVector2D(Width * 0.5f, 0.f), FVector2D(Width, 6.f), C / MaxC, Enemy->IsOpenToTwist() ? BrokenColor : ComposureColor);
	};
	if (bShowAllComposure)
	{
		for (TActorIterator<AAnanseEnemyBase> It(Ananse->GetWorld()); It; ++It)
		{
			if (!It->IsDefeated())
			{
				DrawComposureOver(*It, 70.f);
			}
		}
	}

	// --- Over every broken enemy: a pulsing gold "(Triangle) TWIST" (a boss that can't be Twisted
	//     says what to do instead); over a held shield, a ring with the time it has left ---
	{
		const float Now = (float)Ananse->GetWorld()->GetRealTimeSeconds();
		const float Pulse = 0.65f + 0.35f * FMath::Sin(Now * 7.f);
		const bool bPad = Cast<AAnansePlayerController>(PC) && Cast<AAnansePlayerController>(PC)->WasLastInputGamepad();
		for (TActorIterator<AAnanseEnemyBase> It(Ananse->GetWorld()); It; ++It)
		{
			FVector2D Pos;
			if (It->IsDefeated() || !UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, It->GetActorLocation() + FVector(0.f, 0.f, 150.f), Pos, false))
			{
				continue;
			}
			if (It->IsHeldAsShield())
			{
				const float Share = It->GetShieldTimeLeft() / FMath::Max(0.1f, It->GetShieldDuration());
				DrawArc(Out, Layer + 4, Geo, Pos, 24.f, Share, 4.f, FLinearColor(0.95f, 0.95f, 1.f, 0.9f));
				Label(Out, Layer + 4, Geo, Pos + FVector2D(-28.f, -50.f), TEXT("SHIELD"), 12, FLinearColor(0.9f, 0.95f, 1.f));
				continue;
			}
			if (!It->IsOpenToTwist())
			{
				continue;
			}
			if (!It->bTwistable)
			{
				Label(Out, Layer + 4, Geo, Pos - FVector2D(90.f, 30.f), TEXT("REELING - SILK BIND (L2)"), 12, BrokenColor);
				continue;
			}
			FLinearColor C = BrokenColor;
			C.A = Pulse;
			const float Size = 26.f + 6.f * Pulse;
			if (const FSlateBrush* Tri = bPad ? AnanseUIArt::Image(TEXT("T_UI_PadTriangle")) : nullptr)
			{
				FSlateDrawElement::MakeBox(Out, Layer + 5, Geo.ToPaintGeometry(FVector2f(Size, Size), FSlateLayoutTransform(FVector2f(Pos + FVector2D(-48.f - Size * 0.5f, -36.f - Size * 0.5f)))), Tri, ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, Pulse));
			}
			FSlateDrawElement::MakeText(Out, Layer + 5, Geo.ToPaintGeometry(FVector2f(200.f, 40.f), FSlateLayoutTransform(FVector2f(Pos + FVector2D(bPad ? -30.f : -50.f, -50.f)))),
				bPad ? FString(TEXT("TWIST")) : FString(TEXT("[V] TWIST")), AnanseUIArt::TitleFont(FMath::RoundToInt(18.f + 3.f * Pulse)), ESlateDrawEffect::None, C);
			GLastTwistPromptTime = Now;
		}
	}

	// --- Signature (heavy) wind-ups: always marked, red with a double bar, so the big one is readable ---
	for (TActorIterator<AAnanseEnemyBase> It(Ananse->GetWorld()); It; ++It)
	{
		FVector2D Pos;
		if (!It->IsDefeated() && It->bSignatureAttack && It->GetAttackPhase() == EAnanseEnemyAttackPhase::Telegraph
			&& UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, It->GetActorLocation() + FVector(0.f, 0.f, 240.f), Pos, false))
		{
			Pos.Y = FMath::Max(Pos.Y, 125.f); // never hidden above the screen or under the boss bar when he's close
			const float Pulse = 0.6f + 0.4f * FMath::Sin((float)Ananse->GetWorld()->GetRealTimeSeconds() * 14.f);
			Frame(Out, Layer + 5, Geo, Pos, 22.f + 6.f * Pulse, 5.f, FLinearColor(1.f, 0.1f, 0.05f, Pulse));
			Label(Out, Layer + 6, Geo, Pos - FVector2D(9.f, 16.f), TEXT("!!"), 22, FLinearColor(1.f, 0.9f, 0.85f));
		}
	}

	// --- Danger markers (Settings > Colour-blind-safe markers): a shape, not just a colour ---
	if (AnanseSettings::Get().bColourBlindMarkers)
	{
		for (TActorIterator<AAnanseEnemyBase> It(Ananse->GetWorld()); It; ++It)
		{
			FVector2D Pos;
			if (!It->IsDefeated() && It->GetAttackPhase() != EAnanseEnemyAttackPhase::Idle
				&& UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, It->GetActorLocation() + FVector(0.f, 0.f, 200.f), Pos, false))
			{
				Frame(Out, Layer + 4, Geo, Pos, 16.f, 4.f, FLinearColor(0.1f, 0.6f, 1.f));
				Label(Out, Layer + 5, Geo, Pos - FVector2D(5.f, 12.f), TEXT("!"), 18, FLinearColor::White);
			}
		}
		for (TActorIterator<AAnanseExplosivePot> It(Ananse->GetWorld()); It; ++It)
		{
			FVector2D Pos;
			if (!It->HasExploded() && FVector::Dist(It->GetActorLocation(), Ananse->GetActorLocation()) < 1800.f
				&& UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, It->GetActorLocation() + FVector(0.f, 0.f, 90.f), Pos, false))
			{
				Label(Out, Layer + 4, Geo, Pos - FVector2D(22.f, 10.f), TEXT("[ POT ]"), 10, FLinearColor(0.1f, 0.6f, 1.f));
			}
		}
	}

	// --- Floating numbers ---
	{
		TArray<AnanseFeedback::FFloatingNumber>& Numbers = AnanseFeedback::GetNumbers();
		const double Now = Ananse->GetWorld()->GetRealTimeSeconds();
		Numbers.RemoveAll([Now](const AnanseFeedback::FFloatingNumber& N) { return Now - N.SpawnTime > AnanseFeedback::NumberLifetime || Now < N.SpawnTime; });
		for (const AnanseFeedback::FFloatingNumber& N : Numbers)
		{
			const float Age = (float)(Now - N.SpawnTime) / AnanseFeedback::NumberLifetime;
			FVector2D Pos;
			if (UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, N.Location + FVector(0.f, 0.f, 80.f * Age), Pos, false))
			{
				FLinearColor C = N.Color;
				C.A = 1.f - Age * Age;
				Label(Out, Layer + 5, Geo, Pos, N.Text, FMath::RoundToInt(13.f * N.Scale), C);
			}
		}
	}

	// --- Name labels over enemies and interactables ---
	if (CVarAnanseShowLabels.GetValueOnGameThread() > 0)
	{
		for (TActorIterator<AActor> It(Ananse->GetWorld()); It; ++It)
		{
			const AActor* Actor = *It;
			if (Actor->IsHidden() || FVector::DistSquared(Actor->GetActorLocation(), Ananse->GetActorLocation()) > FMath::Square(2600.f))
			{
				continue;
			}
			if (const AAnanseEnemyBase* E = Cast<AAnanseEnemyBase>(Actor)) { if (E->IsDefeated()) { continue; } }
			const FString Name = LabelFor(Actor);
			if (Name.IsEmpty())
			{
				continue;
			}
			float Height = Cast<AAnanseEnemyBase>(Actor) ? 175.f : (Cast<AAnanseGate>(Actor) ? 230.f : 90.f);
			if (const AAnanseStoryFigure* F = Cast<AAnanseStoryFigure>(Actor))
			{
				Height = F->Figure == EAnanseFigureKind::OwuoHerald ? 290.f : 170.f; // origin at the feet
			}
			FVector2D Pos;
			if (UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, Actor->GetActorLocation() + FVector(0.f, 0.f, Height), Pos, false))
			{
				const FLinearColor C = Cast<AAnanseEnemyBase>(Actor) ? FLinearColor(1.f, 0.75f, 0.7f) : FLinearColor(0.75f, 0.95f, 1.f);
				Label(Out, Layer + 3, Geo, Pos - FVector2D(Name.Len() * 3.6f, 0.f), Name, 10, C);
			}
		}
	}

	// --- Area banner ---
	if (const AAnansePlayerController* BannerPC = Cast<AAnansePlayerController>(PC))
	{
		const float A = BannerPC->GetAreaBannerAlpha();
		if (A > 0.f)
		{
			const FString Area = BannerPC->GetAreaBanner().ToString();
			FLinearColor C = Accent;
			C.A = A;
			Label(Out, Layer + 6, Geo, FVector2D(ScreenSize.X * 0.5f - Area.Len() * 11.f, ScreenSize.Y * 0.26f), Area, 30, C);
		}
	}

	// --- Lock-on marker ---
	if (const UAnanseLockOnComponent* LockOn = Ananse->GetLockOnComponent())
	{
		if (AActor* Target = LockOn->GetLockedTarget())
		{
			FVector2D Pos;
			if (UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, LockOn->GetLockedTargetLocation(), Pos, false))
			{
				Frame(Out, Layer + 4, Geo, Pos, 22.f, 3.f, Accent);
				Label(Out, Layer + 5, Geo, Pos + FVector2D(-26.f, 26.f), TEXT("LOCKED"), 9, Accent);
			}
			if (AAnanseEnemyBase* Enemy = Cast<AAnanseEnemyBase>(Target))
			{
				DrawComposureOver(Enemy, 110.f);
			}
		}
	}

	// --- Boss bar (any boss while it is fighting). The Sunsum frame is Ananse's alone: bosses keep the
	//     plain bar until Jaymin's art for major and minor bosses arrives ---
	bool bBossBarShown = false;
	for (TActorIterator<AAnanseHungryGhost> It(Ananse->GetWorld()); It; ++It)
	{
		if (It->bIsBoss && It->bAware && !It->IsDefeated())
		{
			const UAbilitySystemComponent* BASC = It->GetAbilitySystemComponent();
			const float BH = Attr(BASC, UAnanseAttributeSet::GetHealthAttribute());
			const float BMax = FMath::Max(1.f, Attr(BASC, UAnanseAttributeSet::GetMaxHealthAttribute()));
			const float BC = Attr(BASC, UAnanseAttributeSet::GetComposureAttribute());
			const float BCMax = FMath::Max(1.f, Attr(BASC, UAnanseAttributeSet::GetMaxComposureAttribute()));
			if (false) // (kept for when the boss art lands: a framed bar in the same place)
			{
				const FVector2D BossSize(440.f, 440.f / AnanseUIArt::SunsumAspect);
				const FVector2D BossPos(ScreenSize.X * 0.5f - BossSize.X * 0.5f, -6.f);
				bBossBarShown = true;
				DrawSunsumBar(Out, Layer + 1, Geo, BossPos, BossSize, BH / BMax, FLinearColor(1.f, 0.35f, 0.28f));
				const FString Name = It->DisplayName.ToString();
				Label(Out, Layer + 5, Geo, FVector2D(ScreenSize.X * 0.5f - Name.Len() * 4.6f, BossPos.Y + BossSize.Y * 0.62f), Name, 13, AnanseUIArt::Gold);
				Bar(Out, Layer + 5, Geo, FVector2D(ScreenSize.X * 0.5f - 130.f, BossPos.Y + BossSize.Y * 0.62f + 26.f), FVector2D(260.f, 5.f), BC / BCMax, It->IsOpenToTwist() ? BrokenColor : ComposureColor);
			}
			else
			{
				const FVector2D BossPos(ScreenSize.X * 0.5f - 260.f, 28.f);
				Label(Out, Layer + 2, Geo, BossPos + FVector2D(0.f, -4.f), It->DisplayName.ToString(), 13, Accent);
				Bar(Out, Layer + 1, Geo, BossPos + FVector2D(0.f, 22.f), FVector2D(520.f, 12.f), BH / BMax, HealthColor);
				Bar(Out, Layer + 1, Geo, BossPos + FVector2D(0.f, 40.f), FVector2D(520.f, 6.f), BC / BCMax, It->IsOpenToTwist() ? BrokenColor : ComposureColor);
			}
			break;
		}
	}

	// --- Story card and tutorial prompt ---
	if (const AAnansePlayerController* APC = Cast<AAnansePlayerController>(PC))
	{
		const FString Objective = APC->GetObjective().ToString();
		if (!Objective.IsEmpty())
		{
			const FVector2D ObjSize(640.f, 34.f);
			const FVector2D ObjPos(ScreenSize.X * 0.5f - ObjSize.X * 0.5f, bBossBarShown ? 160.f : 84.f);
			Box(Out, Layer + 1, Geo, ObjPos, ObjSize, Panel);
			Label(Out, Layer + 2, Geo, ObjPos + FVector2D(16.f, 7.f), FString::Printf(TEXT("OBJECTIVE:  %s"), *Objective), 12, Accent);
		}
		const FString Title = APC->GetCardTitle().ToString();
		const FString Body = APC->GetCardBody().ToString();
		if (!Title.IsEmpty() || !Body.IsEmpty())
		{
			const FVector2D CardSize(780.f, 190.f);
			const FVector2D CardPos = (ScreenSize - CardSize) * 0.5f - FVector2D(0.f, 80.f);
			Box(Out, Layer + 6, Geo, CardPos, CardSize, FLinearColor(0.f, 0.f, 0.f, 0.75f));
			FSlateDrawElement::MakeText(Out, Layer + 7, Geo.ToPaintGeometry(FVector2f(740.f, 50.f), FSlateLayoutTransform(FVector2f(CardPos + FVector2D(28.f, 18.f)))), Title, AnanseUIArt::TitleFont(24), ESlateDrawEffect::None, Accent);
			Label(Out, Layer + 7, Geo, CardPos + FVector2D(28.f, 72.f), Body, 15, Text);
		}
		const FString Prompt = APC->GetPromptText().ToString();
		if (!Prompt.IsEmpty())
		{
			const FVector2D PromptSize(860.f, 48.f);
			const FVector2D PromptPos(ScreenSize.X * 0.5f - PromptSize.X * 0.5f, ScreenSize.Y - 180.f);
			Box(Out, Layer + 6, Geo, PromptPos, PromptSize, Panel);
			Label(Out, Layer + 7, Geo, PromptPos + FVector2D(20.f, 11.f), Prompt, 15, Text);
		}
		// Subtitles with the speaker's name (Settings > Subtitles)
		const FString Line = APC->GetSubtitleLine().ToString();
		if (!Line.IsEmpty() && AnanseSettings::Get().bSubtitles)
		{
			const FString Speaker = APC->GetSubtitleSpeaker().ToString();
			const FVector2D SubSize(860.f, 50.f);
			const FVector2D SubPos(ScreenSize.X * 0.5f - SubSize.X * 0.5f, ScreenSize.Y - 124.f);
			Box(Out, Layer + 6, Geo, SubPos, SubSize, FLinearColor(0.f, 0.f, 0.f, 0.7f));
			Label(Out, Layer + 7, Geo, SubPos + FVector2D(18.f, 14.f), Speaker.IsEmpty() ? Line : FString::Printf(TEXT("%s:  %s"), *Speaker, *Line), 14, Speaker.IsEmpty() ? Text : FLinearColor(1.f, 0.9f, 0.6f));
		}
	}

	// --- Controls hint (bottom left; follows the last device used) ---
	if (const AAnansePlayerController* HintPC = Cast<AAnansePlayerController>(PC))
	{
		const bool bPad = HintPC->WasLastInputGamepad();
		if (HintPC->IsControlsHintShown())
		{
			// From the player's own button map (Settings > Controls)
			auto K = [bPad](const TCHAR* Id)
			{
				for (const FAnanseControl& C : AnanseSettings::Controls())
				{
					if (C.Id == Id) { return AnanseSettings::KeyName(bPad ? AnanseSettings::PadKey(C) : AnanseSettings::KeyboardKey(C)).ToString(); }
				}
				return FString();
			};
			const TArray<FString> Lines = {
				FString::Printf(TEXT("%s%s  attack"), *K(TEXT("LightAttack")), bPad ? TEXT("") : TEXT(" / left click")),
				FString::Printf(TEXT("%s throw staff   %s recall"), *K(TEXT("ThrowStaff")), *K(TEXT("RecallStaff"))),
				FString::Printf(TEXT("%s Silk Pull   %s Silk Bind"), *K(TEXT("SilkPull")), *K(TEXT("SilkBind"))),
				FString::Printf(TEXT("%s  slip"), *K(TEXT("Slip"))),
				FString::Printf(TEXT("%s  Twist"), *K(TEXT("Twist"))),
				FString::Printf(TEXT("%s lock on   %s %s switch"), *K(TEXT("LockOn")), *K(TEXT("SwitchTargetLeft")), *K(TEXT("SwitchTargetRight"))),
				FString::Printf(TEXT("%s  jump"), *K(TEXT("Jump"))),
				FString::Printf(TEXT("%s  pause   %s  hide this"), bPad ? TEXT("Options") : TEXT("Esc / P"), *K(TEXT("ToggleHint"))) };
			const FVector2D HintPos(24.f, ScreenSize.Y - 40.f - Lines.Num() * 20.f);
			Box(Out, Layer, Geo, HintPos - FVector2D(10.f, 10.f), FVector2D(380.f, Lines.Num() * 20.f + 20.f), Panel);
			for (int32 i = 0; i < Lines.Num(); ++i)
			{
				Label(Out, Layer + 2, Geo, HintPos + FVector2D(0.f, i * 20.f), Lines[i], 10, Text);
			}
		}
		else
		{
			Label(Out, Layer + 2, Geo, FVector2D(24.f, ScreenSize.Y - 34.f), bPad ? TEXT("Share: show controls") : TEXT("H: show controls"), 9, Text);
		}
	}

	// --- Twist prompt ---
	if (AAnanseEnemyBase* Broken = UAnanseGA_Twist::FindTwistTarget(Ananse))
	{
		FVector2D Pos;
		if (UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, Broken->GetActorLocation() + FVector(0.f, 0.f, 160.f), Pos, false))
		{
			Label(Out, Layer + 5, Geo, Pos - FVector2D(50.f, 20.f), TEXT("TWIST"), 14, BrokenColor);
		}
		Box(Out, Layer + 4, Geo, FVector2D(ScreenSize.X * 0.5f - 110.f, ScreenSize.Y - 110.f), FVector2D(220.f, 40.f), Panel);
		Label(Out, Layer + 5, Geo, FVector2D(ScreenSize.X * 0.5f - 90.f, ScreenSize.Y - 102.f), GetTwistPromptText(), 14, BrokenColor);
	}

	return Layer + 8;
}
