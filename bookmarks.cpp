#include "pch.h"

#include "bookmarks.h"

#include "unitysdk/RPG/GameCore/AdventureStatic.h"
#include "unitysdk/UnityEngine/GameObject.h"
#include "unitysdk/UnityEngine/Transform.h"
#include "unitysdk/UnityEngine/Vector3.h"

namespace Bookmarks
{
	static constexpr int MaxBookmarks = 32;
	static constexpr int NameLength = 48;
	struct Bookmark
	{
		char Name[NameLength];
		float X;
		float Y;
		float Z;
	};

	static Bookmark Items[MaxBookmarks] = {};
	static int ItemCount = 0;
	static char NewName[NameLength] = "Bookmark";
	static char Status[160] = "Idle";
	static bool SaveRequested = false;
	static int TeleportRequest = -1;
	static int DeleteRequest = -1;

	static void SanitizeName(char* Name)
	{
		for (int i = 0; Name[i]; ++i)
		{
			if (Name[i] == '|' || Name[i] == '\r' || Name[i] == '\n')
			{
				Name[i] = '_';
			}
		}

		if (!Name[0])
		{
			strncpy_s(Name, NameLength, "Bookmark", _TRUNCATE);
		}
	}

	static void SaveFile()
	{
		FILE* File = NULL;

		if (fopen_s(&File, "pipsi-bookmarks.txt", "w") != 0 || !File)
		{
			strncpy_s(Status, "Could not write pipsi-bookmarks.txt", _TRUNCATE);
			return;
		}

		for (int i = 0; i < ItemCount; ++i)
		{
			fprintf(File, "%s|%.2f|%.2f|%.2f\n", Items[i].Name, Items[i].X, Items[i].Y, Items[i].Z);
		}

		fclose(File);
	}

	static void LoadFile()
	{
		FILE* File = NULL;
		ItemCount = 0;

		if (fopen_s(&File, "pipsi-bookmarks.txt", "r") != 0 || !File)
		{
			return;
		}

		char Line[256] = {};

		while (ItemCount < MaxBookmarks && fgets(Line, sizeof(Line), File))
		{
			char Name[NameLength] = {};
			float X = 0.0f;
			float Y = 0.0f;
			float Z = 0.0f;

			if (sscanf_s(Line, "%47[^|]|%f|%f|%f", Name, (unsigned)_countof(Name), &X, &Y, &Z) == 4)
			{
				Bookmark& Item = Items[ItemCount++];
				strncpy_s(Item.Name, sizeof(Item.Name), Name, _TRUNCATE);
				Item.X = X;
				Item.Y = Y;
				Item.Z = Z;
			}
		}

		fclose(File);
	}

	static UnityEngine::Transform* GetPlayerTransform()
	{
		RPG::GameCore::GameEntity* Player = RPG::GameCore::AdventureStatic::GetLocalPlayer();

		if (!Player)
		{
			return NULL;
		}

		UnityEngine::GameObject* GameObject = Player->get_UnityGO();

		if (!GameObject)
		{
			return NULL;
		}

		return GameObject->get_transform();
	}

	static int FindByName(const char* Name)
	{
		for (int i = 0; i < ItemCount; ++i)
		{
			if (strcmp(Items[i].Name, Name) == 0)
			{
				return i;
			}
		}

		return -1;
	}

	static void ProcessRequests()
	{
		if (!SaveRequested && TeleportRequest < 0 && DeleteRequest < 0)
		{
			return;
		}

		if (SaveRequested)
		{
			SaveRequested = false;
			UnityEngine::Transform* Transform = GetPlayerTransform();

			if (!Transform)
			{
				strncpy_s(Status, "Waiting for player...", _TRUNCATE);
				return;
			}

			UnityEngine::Vector3 Position = Transform->get_position();
			char Name[NameLength] = {};
			strncpy_s(Name, sizeof(Name), NewName, _TRUNCATE);
			SanitizeName(Name);
			int Existing = FindByName(Name);

			if (Existing >= 0)
			{
				Items[Existing].X = Position.x;
				Items[Existing].Y = Position.y;
				Items[Existing].Z = Position.z;
				snprintf(Status, sizeof(Status), "Updated '%s' at (%.1f, %.1f, %.1f).", Name, Position.x, Position.y, Position.z);
			}
			else if (ItemCount < MaxBookmarks)
			{
				Bookmark& Item = Items[ItemCount++];
				strncpy_s(Item.Name, sizeof(Item.Name), Name, _TRUNCATE);
				Item.X = Position.x;
				Item.Y = Position.y;
				Item.Z = Position.z;
				snprintf(Status, sizeof(Status), "Saved '%s' at (%.1f, %.1f, %.1f).", Name, Position.x, Position.y, Position.z);
			}
			else
			{
				strncpy_s(Status, "Bookmark list is full (32). Delete one first.", _TRUNCATE);
			}

			SaveFile();
			PipsiLog("Bookmarks: %s", Status);
		}

		if (TeleportRequest >= 0)
		{
			int Index = TeleportRequest;
			TeleportRequest = -1;

			if (Index < 0 || Index >= ItemCount)
			{
				return;
			}

			UnityEngine::Transform* Transform = GetPlayerTransform();

			if (!Transform)
			{
				strncpy_s(Status, "Waiting for player...", _TRUNCATE);
				return;
			}

			UnityEngine::Vector3 Position = { Items[Index].X, Items[Index].Y, Items[Index].Z };
			Transform->set_position(Position);
			snprintf(Status, sizeof(Status), "Teleported to '%s'.", Items[Index].Name);
			PipsiLog("Bookmarks: teleported to '%s' at (%.1f, %.1f, %.1f).",
				Items[Index].Name, Items[Index].X, Items[Index].Y, Items[Index].Z);
		}

		if (DeleteRequest >= 0)
		{
			int Index = DeleteRequest;
			DeleteRequest = -1;

			if (Index < 0 || Index >= ItemCount)
			{
				return;
			}

			char Removed[NameLength] = {};
			strncpy_s(Removed, sizeof(Removed), Items[Index].Name, _TRUNCATE);

			for (int i = Index; i + 1 < ItemCount; ++i)
			{
				Items[i] = Items[i + 1];
			}

			ItemCount--;
			snprintf(Status, sizeof(Status), "Deleted '%s'.", Removed);
			SaveFile();
		}
	}

	void Menu()
	{
		ImGui::BeginRiskyPanel("Teleport Bookmarks", "MED");

		ImGui::TextDisabled("Save your current position and teleport back later.");
		ImGui::SetNextItemWidth(220.0f);
		ImGui::InputText("##BookmarkName", NewName, sizeof(NewName));

		ImGui::SameLine();

		if (ImGui::Button("Save Current"))
		{
			SaveRequested = true;
		}

		if (ItemCount > 0)
		{
			if (ImGui::BeginChild("##BookmarkList", ImVec2(0.0f, 150.0f), ImGuiChildFlags_Borders))
			{
				for (int i = 0; i < ItemCount; ++i)
				{
					ImGui::PushID(i);
					ImGui::Text("%s  (%.1f, %.1f, %.1f)", Items[i].Name, Items[i].X, Items[i].Y, Items[i].Z);
					ImGui::SameLine();

					if (ImGui::SmallButton("Teleport"))
					{
						TeleportRequest = i;
					}

					ImGui::SameLine();

					if (ImGui::SmallButton("Delete"))
					{
						DeleteRequest = i;
					}

					ImGui::PopID();
				}
			}

			ImGui::EndChild();
		}
		else
		{
			ImGui::TextDisabled("No bookmarks yet.");
		}

		ImGui::TextWrapped("Status: %s", Status);
		ImGui::EndGroupPanel();
	}

	void BeforeFrame()
	{
	}

	void OnFrame()
	{
	}

	void Update()
	{
		ProcessRequests();
	}

	bool Setup()
	{
		LoadFile();
		PipsiLog("Bookmarks: loaded %d saved positions.", ItemCount);
		return TRUE;
	}
}
