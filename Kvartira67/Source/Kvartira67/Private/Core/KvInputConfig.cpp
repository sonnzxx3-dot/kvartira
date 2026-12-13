#include "Core/KvInputConfig.h"

#include "InputMappingContext.h"
#include "InputAction.h"
#include "InputModifiers.h"
#include "InputTriggers.h"
#include "EnhancedActionKeyMapping.h"

const FName UKvInputConfig::MoveActionName = TEXT("IA_KvMove");
const FName UKvInputConfig::LookActionName = TEXT("IA_KvLook");
const FName UKvInputConfig::InteractActionName = TEXT("IA_KvInteract");
const FName UKvInputConfig::JournalActionName = TEXT("IA_KvJournal");
const FName UKvInputConfig::MuteActionName = TEXT("IA_KvMute");
const FName UKvInputConfig::PauseActionName = TEXT("IA_KvPause");
const FName UKvInputConfig::SprintActionName = TEXT("IA_KvSprint");

namespace
{
	UInputMappingContext* CachedMapping = nullptr;
	TMap<FName, UInputAction*> CachedActions;
}

UInputAction* UKvInputConfig::GetAction(FName ActionName)
{
	if (UInputAction** Found = CachedActions.Find(ActionName)) return *Found;
	return nullptr;
}

UInputMappingContext* UKvInputConfig::LoadDefaultMapping()
{
	if (CachedMapping) return CachedMapping;

	// 1) если в настройках проекта/Blueprint указан ассет — используем его
	const UKvInputConfig* CDO = GetDefault<UKvInputConfig>();
	if (CDO && !CDO->DefaultMapping.IsNull())
	{
		if (UInputMappingContext* Loaded = CDO->DefaultMapping.LoadSynchronous())
		{
			return Loaded;
		}
	}

	// 2) иначе собираем минимальный контекст в рантайме: WASD + мышь + E/J/M/Esc/Shift
	UInputMappingContext* IMC = NewObject<UInputMappingContext>(GetTransientPackage(), TEXT("IMC_KvDefault"));
	IMC->AddToRoot();
	CachedMapping = IMC;

	auto MakeAction = [](const TCHAR* Name, EInputActionValueType Type) -> UInputAction*
	{
		UInputAction* A = NewObject<UInputAction>(GetTransientPackage(), Name);
		A->ValueType = Type;
		A->AddToRoot();
		CachedActions.Add(FName(Name), A);
		return A;
	};

	UInputAction* Move = MakeAction(*MoveActionName.ToString(), EInputActionValueType::Axis2D);
	UInputAction* Look = MakeAction(*LookActionName.ToString(), EInputActionValueType::Axis2D);
	UInputAction* Interact = MakeAction(*InteractActionName.ToString(), EInputActionValueType::Boolean);
	UInputAction* Journal = MakeAction(*JournalActionName.ToString(), EInputActionValueType::Boolean);
	UInputAction* Mute = MakeAction(*MuteActionName.ToString(), EInputActionValueType::Boolean);
	UInputAction* Pause = MakeAction(*PauseActionName.ToString(), EInputActionValueType::Boolean);
	UInputAction* Sprint = MakeAction(*SprintActionName.ToString(), EInputActionValueType::Boolean);

	// Move: Axis2D. X — вправо/влево, Y — вперёд/назад.
	// W/S переставляют ось Y (swizzle YXZ), A — отрицание по X, D — как есть.
	{
		IMC->MapKey(Move, EKeys::W).Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(IMC));

		FEnhancedActionKeyMapping& S = IMC->MapKey(Move, EKeys::S);
		S.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(IMC));
		S.Modifiers.Add(NewObject<UInputModifierNegate>(IMC));

		IMC->MapKey(Move, EKeys::D);

		FEnhancedActionKeyMapping& A = IMC->MapKey(Move, EKeys::A);
		A.Modifiers.Add(NewObject<UInputModifierNegate>(IMC));
	}

	// Look: мышиный дельта-вектор как Axis2D (X — yaw, Y — pitch)
	IMC->MapKey(Look, EKeys::Mouse2D);

	IMC->MapKey(Interact, EKeys::E);
	IMC->MapKey(Interact, EKeys::LeftMouseButton);
	IMC->MapKey(Journal, EKeys::J);
	IMC->MapKey(Mute, EKeys::M);
	IMC->MapKey(Pause, EKeys::Escape);
	IMC->MapKey(Sprint, EKeys::LeftShift);

	return IMC;
}
