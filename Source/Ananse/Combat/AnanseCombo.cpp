// Legend of Ananse

#include "AnanseCombo.h"
#include "Ananse.h"
#include "HAL/IConsoleManager.h"

namespace AnanseCombo
{
	using AnanseArt::EMove;

	const TArray<FAnanseComboMove>& All()
	{
		// Id, Name, Pad, Clip, Fallback, Tuning, Duration, Reach, Radius, Health, Composure, Knockback, LaunchZ, Heavy, Ends
		static const TArray<FAnanseComboMove> Moves = {
			{ TEXT("L1"), TEXT("Web Strike"), TEXT("Square"), EMove::LightA, 0, 0, 0.45f, 170.f, 70.f, 1.f, 1.f, 220.f, 0.f, false, false },
			{ TEXT("L2"), TEXT("Backhand"), TEXT("Square, Square"), EMove::LightB, 1, 1, 0.45f, 170.f, 70.f, 1.f, 1.f, 220.f, 0.f, false, false },
			{ TEXT("L3"), TEXT("Overhead Chop"), TEXT("Square x3"), EMove::LightC, 2, 2, 0.55f, 180.f, 70.f, 1.f, 1.f, 450.f, 0.f, false, false },
			{ TEXT("L4"), TEXT("Spider's Flurry (string ender)"), TEXT("Square x4"), EMove::ComboEnder, 2, 2, 0.8f, 190.f, 85.f, 1.3f, 1.5f, 500.f, 0.f, false, true },
			{ TEXT("H0"), TEXT("Heavy Slash (finisher)"), TEXT("Triangle"), EMove::HeavySlash, 3, 2, 0.75f, 200.f, 80.f, 1.6f, 2.f, 450.f, 0.f, true, true },
			{ TEXT("H1"), TEXT("Turning Sweep"), TEXT("Square, Triangle"), EMove::Spin360, 3, 2, 0.75f, 190.f, 110.f, 1.4f, 1.8f, 400.f, 0.f, true, true },
			{ TEXT("H2"), TEXT("Anansesem Finisher (light, light, heavy)"), TEXT("Square, Square, Triangle"), EMove::LLHFinisher, 3, 2, 0.9f, 200.f, 90.f, 1.8f, 2.2f, 520.f, 0.f, true, true },
			{ TEXT("H3"), TEXT("Rising Thread (launcher)"), TEXT("Square x3, Triangle"), EMove::Launcher, 3, 2, 0.6f, 170.f, 70.f, 1.2f, 1.5f, 120.f, 650.f, true, true },
			{ TEXT("H4"), TEXT("Whirlwind (after the full string)"), TEXT("Square x4, Triangle"), EMove::Whirlwind, 3, 2, 0.9f, 200.f, 130.f, 1.5f, 1.8f, 480.f, 0.f, true, true },
			{ TEXT("A1"), TEXT("Air Strike"), TEXT("Cross, then Square"), EMove::AirStrike, 1, 1, 0.5f, 180.f, 80.f, 1.1f, 1.2f, 250.f, 0.f, false, false },
			{ TEXT("A2"), TEXT("Air Slam"), TEXT("Cross, then Triangle"), EMove::AirSlam, 3, 2, 0.7f, 220.f, 140.f, 1.8f, 2.f, 380.f, 0.f, true, true },
			{ TEXT("K1"), TEXT("Slip Kick (breaks Composure)"), TEXT("Circle, then Square"), EMove::Kick, 0, 0, 0.5f, 520.f, 75.f, 0.6f, 4.f, 350.f, 0.f, false, true },
		};
		return Moves;
	}

	static const FAnanseComboMove& Find(const TCHAR* Id)
	{
		for (const FAnanseComboMove& M : All())
		{
			if (FCString::Strcmp(M.Id, Id) == 0)
			{
				return M;
			}
		}
		return All()[0];
	}

	const FAnanseComboMove& Resolve(int32 LightsSoFar, bool bHeavy, bool bAirborne, bool bAfterSlip)
	{
		if (bAirborne)
		{
			return Find(bHeavy ? TEXT("A2") : TEXT("A1"));
		}
		if (bAfterSlip && !bHeavy)
		{
			return Find(TEXT("K1"));
		}
		static const TCHAR* const Lights[] = { TEXT("L1"), TEXT("L2"), TEXT("L3"), TEXT("L4") };
		static const TCHAR* const Heavies[] = { TEXT("H0"), TEXT("H1"), TEXT("H2"), TEXT("H3"), TEXT("H4") };
		return bHeavy ? Find(Heavies[FMath::Clamp(LightsSoFar, 0, 4)]) : Find(Lights[FMath::Clamp(LightsSoFar, 0, 3)]);
	}
}

#if !UE_BUILD_SHIPPING
// Ananse.Moves: the move sheet (inputs, damage and Composure scales), and whether each Mixamo clip is imported
static FAutoConsoleCommand GAnanseMovesCommand(TEXT("Ananse.Moves"), TEXT("Lists Ananse's staff moves and their PS4 inputs"),
	FConsoleCommandDelegate::CreateLambda([]()
	{
		for (const FAnanseComboMove& M : AnanseCombo::All())
		{
			UE_LOG(LogAnanse, Display, TEXT("MOVESHEET %s | %s | %s | health x%.1f composure x%.1f%s | clip %s"), M.Id, M.Name, M.Pad,
				M.HealthScale, M.ComposureScale, M.LaunchZ > 0.f ? TEXT(" launches") : TEXT(""),
				AnanseArt::MoveClip(M.Clip) ? TEXT("Mixamo") : TEXT("Manny fallback"));
		}
	}));
#endif
