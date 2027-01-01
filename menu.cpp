#include "pch.h"

#include "menu.h"

#include "imgui_impl_win32.h"
#include "cheat.h"
#include "d3d11_overlay.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace Menu
{
	static BOOL OnWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
	{
		if (hIl2Cpp)
		{
			Input::UpdateKeyState(uMsg, wParam, lParam);

			if (Input::IsKeyToggled(Options.MenuKey))
			{
				if (ImGui_ImplWin32_WndProcHandler(hWnd, uMsg, wParam, lParam))
				{
					return FALSE;
				}

				switch (uMsg)
				{
				case WM_MOVE:
				case WM_SIZE:
				case WM_ACTIVATE:
				case WM_SETFOCUS:
				case WM_KILLFOCUS:
				case WM_PAINT:
				case WM_ERASEBKGND:
				case WM_ACTIVATEAPP:
				case WM_GETMINMAXINFO:
				case WM_WINDOWPOSCHANGING:
				case WM_WINDOWPOSCHANGED:
				case WM_NCCALCSIZE:
				case WM_NCHITTEST:
				case WM_NCPAINT:
				case WM_NCACTIVATE:
				case WM_SIZING:
				case WM_MOVING:
					break;
				default:
					return FALSE;
				}
			}
		}

		return TRUE;
	}

	static void BeforeFrame()
	{
		Cheat::BeforeFrame();
	}

	static const char* TabNames[] =
	{
		"Home",
		"Adventure",
		"Battle",
		"Movement",
		"Visuals",
		"Misc"
	};

	static int CurrentTab = 0;
	static char SearchBuffer[64] = {};

	void SetCurrentTab(int Tab)
	{
		if (Tab >= 0 && Tab < IM_ARRAYSIZE(TabNames))
		{
			CurrentTab = Tab;
		}
	}

	static void OnFrame()
	{
		if (Cheat::EnsureInitialized())
		{
			if (Input::IsKeyToggled(Options.MenuKey))
			{
				float Scale = Options.MenuCustomScale ? Options.MenuCustomScaleValue : 1.0f;
				float Width = 1180.0f * Scale;
				float Height = 760.0f * Scale;
				ImVec2 Display = ImGui::GetIO().DisplaySize;

				if (Width > Display.x * 0.96f) Width = Display.x * 0.96f;
				if (Height > Display.y * 0.92f) Height = Display.y * 0.92f;

				ImGui::SetNextWindowSize(ImVec2(Width, Height), ImGuiCond_FirstUseEver);

				if (ImGui::Begin("Pipsi-HSR " PIPSI_VERSION " | Endorfinn-Lab"))
				{
					ImGui::TextColored(ImVec4(0.62f, 0.82f, 1.0f, 1.0f), "Pipsi-HSR " PIPSI_VERSION);
					ImGui::TextDisabled("Menu: %s | Panic: %s", Options.MenuKey == 0 ? "NONE" : (Input::GetKeyName(Options.MenuKey) ? Input::GetKeyName(Options.MenuKey) : "UNKNOWN"), Options.PanicKey == 0 ? "NONE" : (Input::GetKeyName(Options.PanicKey) ? Input::GetKeyName(Options.PanicKey) : "UNKNOWN"));
					ImGui::Separator();

					ImGui::BeginChild("##MenuSidebar", ImVec2(ImGui::GetWindowWidth() / 5.0f, -FLT_MIN), ImGuiChildFlags_None);

					if (ImGui::BeginListBox("##MenuTabs", ImVec2(-FLT_MIN, -FLT_MIN)))
					{
						for (int i = 0; i < IM_ARRAYSIZE(TabNames); i++)
						{
							char Label[64];
							const int Count = Cheat::CountActiveFeaturesInTab(i);

							if (i == 0)
							{
								snprintf(Label, sizeof(Label), "%s", TabNames[i]);
							}
							else if (Count > 0)
							{
								snprintf(Label, sizeof(Label), "%s  (%d)", TabNames[i], Count);
							}
							else
							{
								snprintf(Label, sizeof(Label), "%s", TabNames[i]);
							}

							if (ImGui::Selectable(Label, CurrentTab == i))
							{
								CurrentTab = i;
							}
						}

						ImGui::EndListBox();
					}

					ImGui::EndChild();

					ImGui::SameLine();

					if (ImGui::BeginChild("##MenuTabContent", ImVec2(0.0f, -FLT_MIN), ImGuiChildFlags_Borders))
					{
						const char* PanicName = "NONE";

						if (Options.PanicKey != 0)
						{
							const char* Name = Input::GetKeyName(Options.PanicKey);
							PanicName = Name ? Name : "UNKNOWN";
						}

						ImGui::TextColored(ImVec4(0.62f, 0.82f, 1.0f, 1.0f), "Pipsi-HSR " PIPSI_VERSION);
						ImGui::SameLine();
						ImGui::TextDisabled("|");
						ImGui::SameLine();
						ImGui::Text("Active: %d", Cheat::CountActiveFeatures());
						ImGui::SameLine();
						ImGui::TextDisabled("|");
						ImGui::SameLine();
						ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.45f, 1.0f), "Panic: %s", PanicName);

						if (ImGui::IsItemHovered())
						{
							ImGui::SetTooltip("Panic key (%s) or the red button on Home disables every feature toggle instantly.", PanicName);
						}

						ImGui::SameLine();
						ImGui::TextDisabled("| Search scans all tabs");

						bool Searching = SearchBuffer[0] != '\0';
						const float SearchWidth = ImGui::GetContentRegionAvail().x - (Searching ? 62.0f : 0.0f);
						ImGui::SetNextItemWidth(SearchWidth > 80.0f ? SearchWidth : -FLT_MIN);
						ImGui::InputTextWithHint("##MenuSearch", "Search features...", SearchBuffer, sizeof(SearchBuffer));

						if (Searching)
						{
							ImGui::SameLine();

							if (ImGui::SmallButton("Clear"))
							{
								SearchBuffer[0] = '\0';
								Searching = false;
							}
						}

						Cheat::SetMenuSearch(SearchBuffer);
						ImGui::Separator();

						if (Searching)
						{
							ImGui::TextDisabled("Search results across all tabs");
							Cheat::MenuAll();
						}
						else
						{
							switch (CurrentTab)
							{
							case 0:
								Cheat::MenuHome();
								break;
							case 1:
								Cheat::MenuAdventure();
								break;
							case 2:
								Cheat::MenuBattle();
								break;
							case 3:
								Cheat::MenuMovement();
								break;
							case 4:
								Cheat::MenuVisuals();
								break;
							case 5:
								Cheat::MenuMisc();
								break;
							default:
								break;
							}
						}
					}

					ImGui::EndChild();
				}

				ImGui::End();
			}

			Cheat::OnFrame();
		}
	}

	bool Setup()
	{
		if (!D3D11_Overlay::Setup(OnWndProc, BeforeFrame, OnFrame))
		{
			return FALSE;
		}

		if (!Cheat::Setup())
		{
			return FALSE;
		}

		return TRUE;
	}
}
