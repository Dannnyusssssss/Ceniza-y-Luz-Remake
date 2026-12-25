#include "CenizaBalance.h"

#include "CenizaBalanceReader.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaBalance, Log, All);

namespace CenizaBalance
{
	const TCHAR* const BalanceTablePath = TEXT("/Game/Data/DT_Balance.DT_Balance");

	namespace
	{
		constexpr const TCHAR* InputRows[] = {
			TEXT("Input.MouseRadiansPerCount"),
			TEXT("Input.LookRadiansPerSecond"),
			TEXT("Input.StickDeadZone"),
		};

		constexpr const TCHAR* MotionRows[] = {
			TEXT("Player.Radius"),
			TEXT("Player.CapsuleHalfHeight"),
			TEXT("Player.WalkSpeed"),
			TEXT("Player.RunSpeed"),
			TEXT("Player.Acceleration"),
			TEXT("Player.Deceleration"),
			TEXT("Player.TurnRate"),
			TEXT("Player.AttackMoveFactor"),
			TEXT("Dodge.Duration"),
			TEXT("Dodge.StartSpeed"),
			TEXT("Dodge.EndSpeed"),
			TEXT("Dodge.InvulnerableFrom"),
			TEXT("Dodge.InvulnerableTo"),
			TEXT("Dodge.Cooldown"),
			TEXT("Dodge.InputBuffer"),
			TEXT("Camera.Distance"),
			TEXT("Camera.MinDistance"),
			TEXT("Camera.TargetHeight"),
			TEXT("Camera.MinPitch"),
			TEXT("Camera.MaxPitch"),
			TEXT("Camera.InitialPitch"),
			TEXT("Camera.CollisionMargin"),
			TEXT("Camera.ZoomOutRate"),
			TEXT("Camera.ProbeRadius"),
			TEXT("Camera.WallMinDistance"),
			TEXT("Camera.RaiseFullDistance"),
			TEXT("Camera.RaiseHeight"),
			TEXT("Camera.HideRadius"),
			TEXT("Camera.HideTop"),
			TEXT("Camera.HidePointRadius"),
			TEXT("Camera.HideHysteresis"),
			TEXT("Camera.ShowDelay"),
			TEXT("Camera.ShowInterval"),
		};

		void ReadInput(FRowReader& Read, FCenizaInputTuning& Out)
		{
			Out.MouseRadiansPerCount = Read.Get(TEXT("Input.MouseRadiansPerCount"));
			Out.LookRadiansPerSecond = Read.Get(TEXT("Input.LookRadiansPerSecond"));
			Out.StickDeadZone = static_cast<float>(Read.Get(TEXT("Input.StickDeadZone")));
		}
	} // namespace

	const UDataTable* LoadBalanceTable()
	{
		const UDataTable* Table = LoadObject<UDataTable>(nullptr, BalanceTablePath);
		if (!Table)
		{
			UE_LOG(LogCenizaBalance, Error, TEXT("Could not load %s."), BalanceTablePath);
		}
		return Table;
	}

	void LogMissingRows(const TArray<FName>& Missing)
	{
		for (const FName& Name : Missing)
		{
			UE_LOG(LogCenizaBalance, Error, TEXT("Balance row missing: %s."), *Name.ToString());
		}
	}

	TConstArrayView<const TCHAR*> GetRequiredInputRows()
	{
		return MakeArrayView(InputRows);
	}

	TConstArrayView<const TCHAR*> GetRequiredPlayerRows()
	{
		// Motion, camera, input and the combo, in one list (built once).
		static const TArray<const TCHAR*> All = []
		{
			TArray<const TCHAR*> Rows;
			Rows.Append(MotionRows, UE_ARRAY_COUNT(MotionRows));
			Rows.Append(InputRows, UE_ARRAY_COUNT(InputRows));
			Rows.Append(GetComboRowNames());
			return Rows;
		}();
		return All;
	}

	bool LoadInputTuning(const UDataTable* Table, FCenizaInputTuning& Out, TArray<FName>* OutMissing)
	{
		if (!Table)
		{
			return false;
		}
		FRowReader Read(*Table, OutMissing);
		ReadInput(Read, Out);
		return Read.MissingCount == 0;
	}

	bool LoadPlayerTuning(const UDataTable* Table, FCenizaPlayerTuning& Out, TArray<FName>* OutMissing)
	{
		if (!Table)
		{
			return false;
		}
		FRowReader Read(*Table, OutMissing);

		Out.CapsuleRadius = static_cast<float>(Read.Get(TEXT("Player.Radius")));
		Out.CapsuleHalfHeight = static_cast<float>(Read.Get(TEXT("Player.CapsuleHalfHeight")));

		Ceniza::FMovementParams& Move = Out.Player.Movement;
		Move.WalkSpeed = Read.Get(TEXT("Player.WalkSpeed"));
		Move.RunSpeed = Read.Get(TEXT("Player.RunSpeed"));
		Move.Acceleration = Read.Get(TEXT("Player.Acceleration"));
		Move.Deceleration = Read.Get(TEXT("Player.Deceleration"));
		Move.TurnRate = Read.Get(TEXT("Player.TurnRate"));
		Out.Player.AttackMoveFactor = Read.Get(TEXT("Player.AttackMoveFactor"));

		Ceniza::FDodgeParams& Dodge = Out.Player.Dodge;
		Dodge.Duration = Read.Get(TEXT("Dodge.Duration"));
		Dodge.StartSpeed = Read.Get(TEXT("Dodge.StartSpeed"));
		Dodge.EndSpeed = Read.Get(TEXT("Dodge.EndSpeed"));
		Dodge.InvulnerableFrom = Read.Get(TEXT("Dodge.InvulnerableFrom"));
		Dodge.InvulnerableTo = Read.Get(TEXT("Dodge.InvulnerableTo"));
		Dodge.Cooldown = Read.Get(TEXT("Dodge.Cooldown"));
		Out.Player.DodgeInputBuffer = Read.Get(TEXT("Dodge.InputBuffer"));

		ReadComboParams(Read, Out.Player.Combo);

		Ceniza::FCameraParams& Camera = Out.Camera;
		Camera.Distance = Read.Get(TEXT("Camera.Distance"));
		Camera.MinDistance = Read.Get(TEXT("Camera.MinDistance"));
		Out.CameraTargetHeight = static_cast<float>(Read.Get(TEXT("Camera.TargetHeight")));
		Camera.MinPitch = Read.Get(TEXT("Camera.MinPitch"));
		Camera.MaxPitch = Read.Get(TEXT("Camera.MaxPitch"));
		Camera.InitialPitch = Read.Get(TEXT("Camera.InitialPitch"));
		Camera.CollisionMargin = Read.Get(TEXT("Camera.CollisionMargin"));
		Camera.ZoomOutRate = Read.Get(TEXT("Camera.ZoomOutRate"));
		Out.CameraProbeRadius = static_cast<float>(Read.Get(TEXT("Camera.ProbeRadius")));
		Camera.WallMinDistance = Read.Get(TEXT("Camera.WallMinDistance"));
		Camera.RaiseFullDistance = Read.Get(TEXT("Camera.RaiseFullDistance"));
		Camera.RaiseHeight = Read.Get(TEXT("Camera.RaiseHeight"));
		Camera.HideRadius = Read.Get(TEXT("Camera.HideRadius"));
		Camera.HideTop = Read.Get(TEXT("Camera.HideTop"));
		Camera.HidePointRadius = Read.Get(TEXT("Camera.HidePointRadius"));
		Camera.HideHysteresis = Read.Get(TEXT("Camera.HideHysteresis"));
		Camera.ShowDelay = Read.Get(TEXT("Camera.ShowDelay"));
		Camera.ShowInterval = Read.Get(TEXT("Camera.ShowInterval"));

		ReadInput(Read, Out.Input);
		return Read.MissingCount == 0;
	}

	bool LoadPlayerTuning(FCenizaPlayerTuning& Out)
	{
		const UDataTable* Table = LoadBalanceTable();
		TArray<FName> Missing;
		if (!LoadPlayerTuning(Table, Out, &Missing))
		{
			LogMissingRows(Missing);
			return false;
		}
		return true;
	}

	bool LoadInputTuning(FCenizaInputTuning& Out)
	{
		const UDataTable* Table = LoadBalanceTable();
		TArray<FName> Missing;
		if (!LoadInputTuning(Table, Out, &Missing))
		{
			LogMissingRows(Missing);
			return false;
		}
		return true;
	}
} // namespace CenizaBalance
