#include "pch.h"

#include "noclip.h"

#include <cmath>

namespace Noclip
{
	static HOOK SetPositionAndRotationHook = {};
	static bool HasTargetPosition = false;
	static UnityEngine::Vector3 TargetPosition = {};
	static thread_local bool ApplyingPosition = false;

	static bool IsActive()
	{
		return Options.Noclip && Input::GetKeyStateValue(Options.NoclipKey, Options.NoclipKeyHeld);
	}

	static bool IsGameForeground()
	{
		HWND ForegroundWindow = GetForegroundWindow();

		if (!ForegroundWindow)
		{
			return false;
		}

		DWORD ProcessID = 0;
		GetWindowThreadProcessId(ForegroundWindow, &ProcessID);
		return ProcessID == GetCurrentProcessId();
	}

	static bool IsAdventurePhaseAndPlayerCanMove()
	{
		RPG::Client::GamePhaseManager** GamePhaseManager = RPG::Client::GlobalVars::StaticGet_s_GamePhaseManager();

		if (!GamePhaseManager || !*GamePhaseManager)
		{
			return FALSE;
		}

		if ((*GamePhaseManager)->get_CurrentGamePhaseType() != RPG::Client::GamePhaseType::Adventure)
		{
			return FALSE;
		}

		RPG::Client::ModuleManager** ModuleManager = RPG::Client::GlobalVars::StaticGet_s_ModuleManager();

		if (!ModuleManager || !*ModuleManager)
		{
			return FALSE;
		}

		RPG::Client::GamePlayLockModule* GamePlayLockModule = (*ModuleManager)->GamePlayLockModule;

		if (!GamePlayLockModule)
		{
			return FALSE;
		}

		if (GamePlayLockModule->IsLockBy(RPG::Client::LockSource::TaskLockPlayerControl) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::TaskLockAll) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::UI) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::UIWithoutSound) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::PauseGame) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::PropInteract) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::FullScreenLock) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::Teleport))
		{
			return FALSE;
		}

		return TRUE;
	}

	static bool GetLocalPlayerTransform(UnityEngine::Transform** OutTransform)
	{
		if (!OutTransform)
		{
			return false;
		}

		*OutTransform = NULL;

		RPG::GameCore::GameEntity* LocalPlayer = RPG::GameCore::AdventureStatic::GetLocalPlayer();

		if (!LocalPlayer)
		{
			return false;
		}

		UnityEngine::GameObject* UnityGO = LocalPlayer->get_UnityGO();

		if (!UnityGO)
		{
			return false;
		}

		*OutTransform = UnityGO->get_transform();
		return *OutTransform != NULL;
	}

	static UnityEngine::Vector3 GetMoveDirection(UnityEngine::Transform* PlayerTransform)
	{
		UnityEngine::Transform* ReferenceTransform = PlayerTransform;

		if (Options.NoclipUseCameraDirection)
		{
			UnityEngine::Camera* Camera = UnityEngine::Camera::get_main();

			if (Camera && Camera->get_transform())
			{
				ReferenceTransform = Camera->get_transform();
			}
		}

		UnityEngine::Vector3 Direction = {};

		if (Input::IsKeyHeld('W'))
		{
			Direction += ReferenceTransform->get_forward();
		}

		if (Input::IsKeyHeld('S'))
		{
			Direction -= ReferenceTransform->get_forward();
		}

		if (Input::IsKeyHeld('A'))
		{
			Direction -= ReferenceTransform->get_right();
		}

		if (Input::IsKeyHeld('D'))
		{
			Direction += ReferenceTransform->get_right();
		}

		if (Input::IsKeyHeld(VK_SPACE))
		{
			Direction += ReferenceTransform->get_up();
		}

		if (Input::IsKeyHeld(VK_CONTROL))
		{
			Direction -= ReferenceTransform->get_up();
		}

		float LengthSquared = Direction.x * Direction.x + Direction.y * Direction.y + Direction.z * Direction.z;

		if (LengthSquared > 0.0001f)
		{
			float Scale = 1.0f / std::sqrt(LengthSquared);
			Direction.x *= Scale;
			Direction.y *= Scale;
			Direction.z *= Scale;
		}

		return Direction;
	}

	static void MovePlayerTo(UnityEngine::Transform* PlayerTransform, const UnityEngine::Vector3& Position)
	{
		ApplyingPosition = true;
		PlayerTransform->set_position(Position);
		ApplyingPosition = false;
	}

	static System::Void SetPositionAndRotationDetour(UnityEngine::Transform* _this, UnityEngine::Vector3 position, UnityEngine::Quaternion rotation)
	{
		if (!ApplyingPosition && IsActive())
		{
			UnityEngine::Transform* PlayerTransform = NULL;

			if (GetLocalPlayerTransform(&PlayerTransform) && _this == PlayerTransform &&
				IsGameForeground() && IsAdventurePhaseAndPlayerCanMove())
			{
				return;
			}
		}

		return CALL_ORIGINAL(SetPositionAndRotationHook, SetPositionAndRotationDetour, _this, position, rotation);
	}

	void Menu()
	{
		ImGui::BeginRiskyPanel("Noclip", "MED");

		ImGui::Checkbox("Enable", &Options.Noclip);
		ImGui::SameLine();
		ImGui::Hotkey("##NoclipHotkey", &Options.NoclipKey, &Options.NoclipKeyHeld);
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");

		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Enable the checkbox, then toggle Noclip with the bound key. Set the key to NONE to stay active whenever enabled.");
		}

		if (Options.Noclip)
		{
			ImGui::Indent();

			ImGui::SliderFloat("Speed", &Options.NoclipSpeed, 0.f, 100.f, "%.1f");
			ImGui::Checkbox("Use Camera Direction", &Options.NoclipUseCameraDirection);
			ImGui::TextDisabled("WASD move, Space/Ctrl up/down, Shift boost.");

			ImGui::Unindent();
		}

		ImGui::EndGroupPanel();
	}

	void BeforeFrame()
	{
	}

	void Update()
	{
		UnityEngine::Transform* PlayerTransform = NULL;

		if (!IsActive() || !IsGameForeground() || !IsAdventurePhaseAndPlayerCanMove() || !GetLocalPlayerTransform(&PlayerTransform))
		{
			HasTargetPosition = false;
			return;
		}

		if (!HasTargetPosition)
		{
			TargetPosition = PlayerTransform->get_position();
			HasTargetPosition = true;
		}

		UnityEngine::Vector3 Direction = GetMoveDirection(PlayerTransform);

		if (Direction.x != 0.0f || Direction.y != 0.0f || Direction.z != 0.0f)
		{
			float Speed = Options.NoclipSpeed;

			if (Speed < 0.0f)
			{
				Speed = 0.0f;
			}
			else if (Speed > 100.0f)
			{
				Speed = 100.0f;
			}

			if (Input::IsKeyHeld(VK_SHIFT))
			{
				Speed *= 3.0f;
			}

			float DeltaTime = UnityEngine::Time::get_unscaledDeltaTime();

			if (DeltaTime < 0.0f)
			{
				DeltaTime = 0.0f;
			}
			else if (DeltaTime > 0.1f)
			{
				DeltaTime = 0.1f;
			}

			TargetPosition += Direction * (Speed * DeltaTime);
		}

		// Re-assert the position every frame, even while idle, so gravity and
		// the game's own movement code cannot pull the player out of noclip.
		MovePlayerTo(PlayerTransform, TargetPosition);
	}

	bool Setup()
	{
		if (!IsHookActive(&SetPositionAndRotationHook) && !CreateHook(&SetPositionAndRotationHook, (PBYTE)hIl2Cpp + UNITYENGINE_TRANSFORM_SETPOSITIONANDROTATION_OFFSET, SetPositionAndRotationDetour, TRUE))
		{
			return FALSE;
		}

		return TRUE;
	}
}
