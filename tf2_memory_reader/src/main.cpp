#include <iostream>
#include <thread>
#include <vector>
#include "memory/memory.h"
#include <fstream> // For file operations
#include "memory/scanner.h"
#include "overlay/overlay.h"
#include "math/w2s.h"
#include "tf2/offsets.h"
#include "tf2/entity.h"

#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_dx11.h>

// Global settings for the GUI
bool g_ShowESP = true;
bool g_ShowMenu = true;

void SaveOffsetsToHeader(uintptr_t entList, uintptr_t localPlayer, uintptr_t viewMatrix, uintptr_t clientBase, uintptr_t engineBase) {
    std::cout << "[*] Persisting found offsets to tf2/offsets.h..." << std::endl;
    try {
        std::string filePath = "src/tf2/offsets.h";
        std::ofstream file(filePath, std::ios::trunc);
        
        if (!file.is_open()) {
            throw std::runtime_error("Could not open offsets.h for writing. Check path: " + filePath);
        }

        file << "#pragma once\n";
        file << "#include <cstdint>\n\n";
        file << "// Updated automatically by the memory reader\n";
        file << "namespace offsets {\n";
        file << "    inline uintptr_t dwEntityList = 0x" << std::hex << std::uppercase << entList << ";\n"; //
        file << "    inline uintptr_t dwLocalPlayer = 0x" << std::hex << std::uppercase << localPlayer << ";\n"; //
        file << "    inline uintptr_t dwViewMatrix = 0x" << std::hex << std::uppercase << viewMatrix << ";\n\n"; //
        file << "    // Netvars (Updated manually or via dumper)\n";
        file << "    inline uintptr_t m_iHealth = 0x108;\n";
        file << "    inline uintptr_t m_iTeamNum = 0x128;\n";
        file << "    inline uintptr_t m_vecOrigin = 0x4D4;\n";
        file << "    inline uintptr_t m_lifeState = 0x105;\n";
        file << "}\n";
        
        file.close();
        std::cout << "[+] Offsets saved to tf2/offsets.h" << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "[!] Failed to save offsets: " << e.what() << std::endl;
    }
}

int main() {
    Memory mem;
    std::cout << "--- TF2 64-bit Memory Reader & Overlay ---" << std::endl;
    std::cout << "Looking for tf_win64.exe..." << std::endl;

    while (!mem.Attach("tf_win64.exe")) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    std::cout << "[+] Attached to TF2 (64-bit)!" << std::endl;
    
    try {
        uintptr_t clientBase = mem.GetModuleBase("client.dll");
        uint32_t clientSize = mem.GetModuleSize("client.dll");
        uintptr_t engineBase = mem.GetModuleBase("engine.dll");
        uint32_t engineSize = mem.GetModuleSize("engine.dll");
        
        if (!clientBase) throw std::runtime_error("client.dll module base not found.");
        if (!engineBase) throw std::runtime_error("engine.dll module base not found.");

        uintptr_t foundEntList = 0, foundLocalPlayer = 0, foundViewMatrix = 0;

        std::vector<uint8_t> clientDump(clientSize);
        std::vector<uint8_t> engineDump(engineSize);
        
        std::cout << "[*] Scanning modules..." << std::endl;
        if (!mem.ReadBytes(clientBase, clientDump.data(), clientSize)) 
            throw std::runtime_error("Failed to read client.dll memory.");
        if (!mem.ReadBytes(engineBase, engineDump.data(), engineSize)) 
            throw std::runtime_error("Failed to read engine.dll memory.");

        // --- Pattern Scanning for Critical Offsets ---

        // dwEntityList: Robust 64-bit signature for IClientEntityList pointer
        // dwEntityList: 48 8B 0D [RIP+Offset] 48 8B 01 48 FF 60 18 (IClientEntityList)
        uintptr_t entListInst = PatternScanner::FindPattern(clientDump, "48 8B 0D ? ? ? ? 48 8B 01 48 FF 60 18");
        if (entListInst) {
            foundEntList = PatternScanner::ResolveRIP(mem, clientBase + entListInst, 3, 7) - clientBase; // RIP-relative address
            std::cout << "[+] Found dwEntityList (RIP Resolved): 0x" << std::hex << foundEntList << std::dec << std::endl;
        } else {
            std::cerr << "[!] CRITICAL: dwEntityList signature failed. Using fallback." << std::endl;
            foundEntList = offsets::dwEntityList;
        }

        // dwLocalPlayer: 48 8B 0D [RIP+Offset] 48 85 C9 74 06 48 8B 01 FF 50 20
        uintptr_t localPlayerInst = PatternScanner::FindPattern(clientDump, "48 8B 0D ? ? ? ? 48 85 C9 74 06 48 8B 01 FF 50 20");
        if (localPlayerInst) {
            foundLocalPlayer = PatternScanner::ResolveRIP(mem, clientBase + localPlayerInst, 3, 7) - clientBase;
            std::cout << "[+] Found dwLocalPlayer (RIP Resolved): 0x" << std::hex << foundLocalPlayer << std::dec << std::endl;
        } else {
            std::cerr << "[!] CRITICAL: dwLocalPlayer signature failed. Using fallback." << std::endl;
            foundLocalPlayer = offsets::dwLocalPlayer;
        }

        // --- Pattern Scanning for ViewMatrix (64-bit TF2) ---
        // Common pattern for ViewMatrix in 64-bit Source games (MOV instruction)
        uintptr_t viewMatrixInst = PatternScanner::FindPattern(engineDump, "48 8B 0D ? ? ? ? 48 8B D7");
        if (viewMatrixInst) {
            foundViewMatrix = PatternScanner::ResolveRIP(mem, engineBase + viewMatrixInst, 3, 7) - engineBase;
            std::cout << "[+] Found dwViewMatrix (RIP Resolved): 0x" << std::hex << foundViewMatrix << std::dec << std::endl;
        } else {
            throw std::runtime_error("[!] CRITICAL: ViewMatrix signature failed. Cannot proceed without a valid ViewMatrix.");
        }

        SaveOffsetsToHeader(foundEntList, foundLocalPlayer, foundViewMatrix, clientBase, engineBase);

        clientDump.clear();
        engineDump.clear();

        Overlay overlay;
        if (!overlay.Setup("Team Fortress 2")) {
            throw std::runtime_error("Failed to setup overlay.");
        }

        // Setup Dear ImGui context
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO(); (void)io;
        ImGui::StyleColorsDark();

        // Setup Platform/Renderer backends (Assuming overlay provides these)
        ImGui_ImplWin32_Init(overlay.GetHwnd()); 
        ImGui_ImplDX11_Init(overlay.GetDevice(), overlay.GetDeviceContext());

        // Fix: Tell ImGui the size of the whole screen
        io.DisplaySize = ImVec2((float)overlay.GetWidth(), (float)overlay.GetHeight());

        std::cout << "[*] System Ready. Starting render loop..." << std::endl;

        int frameCount = 0;
        int aliveCount = 0; // Declare here so it persists and is accessible by ImGui
        while (true) {
            ViewMatrix matrix = {};
            uintptr_t localPlayerPtr = 0;
            uintptr_t matrixPtr = 0;
            uintptr_t entityListPtr = 0;
            int currentFrameAliveCount = 0;
            bool isLocalPlayerValid = false;

            overlay.SetClickThrough(!g_ShowMenu); // Fix: Set click-through based on menu visibility

            overlay.StartRender(); // Usually clears the target

            // Start the Dear ImGui frame
            ImGui_ImplDX11_NewFrame();
            ImGui_ImplWin32_NewFrame();
            ImGui::NewFrame();

            // Toggle Menu interaction with the Insert key
            if (ImGui::IsKeyPressed(ImGuiKey_Insert, false)) {
                g_ShowMenu = !g_ShowMenu;
                overlay.SetClickThrough(g_ShowMenu);
            }

            // 1. Setup Full-Screen Overlay Window
            const ImGuiViewport* viewport = ImGui::GetMainViewport();
            ImGui::SetNextWindowPos(viewport->Pos);
            ImGui::SetNextWindowSize(viewport->Size);
            ImGui::SetNextWindowBgAlpha(0.0f); // Make background fully transparent

            ImGuiWindowFlags overlay_flags = ImGuiWindowFlags_NoDecoration | 
                                             ImGuiWindowFlags_NoInputs | 
                                             ImGuiWindowFlags_NoMove | 
                                             ImGuiWindowFlags_NoResize | 
                                             ImGuiWindowFlags_NoSavedSettings | 
                                             ImGuiWindowFlags_NoBringToFrontOnFocus;

            if (ImGui::Begin("##FullScreenOverlay", nullptr, overlay_flags))
            {
                ImDrawList* drawList = ImGui::GetWindowDrawList();

                // --- Diagnostic Overlay ---
                drawList->AddRectFilled({ 5, 5 }, { 15, 15 }, (foundEntList != 0) ? IM_COL32(0, 255, 0, 255) : IM_COL32(255, 0, 0, 255));
                
                drawList->AddRectFilled({ 20, 5 }, { 30, 15 }, (foundViewMatrix != 0) ? IM_COL32(0, 0, 255, 255) : IM_COL32(255, 165, 0, 255));

                localPlayerPtr = (foundLocalPlayer != 0) ? mem.Read<uintptr_t>(clientBase + foundLocalPlayer) : 0;
                isLocalPlayerValid = (localPlayerPtr != 0 && localPlayerPtr < 0x7FFFFFFFFFFF);
                drawList->AddRectFilled({ 35, 5 }, { 45, 15 }, isLocalPlayerValid ? IM_COL32(0, 255, 0, 255) : IM_COL32(255, 0, 0, 255));

                // Visual Debug: White dots for every alive entity found in memory
                for (int i = 0; i < aliveCount; i++)
                    drawList->AddRectFilled({ 5.0f + (i * 4.0f), 20.0f }, { 7.0f + (i * 4.0f), 22.0f }, IM_COL32(255, 255, 255, 255));

                // 2. Logic and ESP Drawing
                // Process logic only if local player is valid and view matrix is found
                if (foundViewMatrix != 0 && isLocalPlayerValid)
                {
                    // The foundViewMatrix offset points to a pointer to the actual ViewMatrix.
                    // We need to read the value at that address to get the true ViewMatrix address.
                    uintptr_t viewMatrixPointerAddress = engineBase + foundViewMatrix;
                    uintptr_t actualViewMatrixAddress = mem.Read<uintptr_t>(viewMatrixPointerAddress);
                    if (actualViewMatrixAddress)
                    {
                        matrix = mem.Read<ViewMatrix>(actualViewMatrixAddress);

                        // Skip entity loop if ESP is disabled via GUI
                        if (g_ShowESP)
                        {
                            // In 64-bit, we must read the pointer to the entity list first
                            entityListPtr = mem.Read<uintptr_t>(clientBase + foundEntList);
                            if (entityListPtr)
                            {
                                currentFrameAliveCount = 0;
                                for (int i = 1; i <= 32; i++) {
                                    uintptr_t entityAddr = mem.Read<uintptr_t>(entityListPtr + (i * 0x10));
                                    if (!entityAddr || entityAddr == localPlayerPtr) continue;

                                    Entity ent;
                                    ent.health = mem.Read<int>(entityAddr + offsets::m_iHealth);
                                    ent.team = mem.Read<int>(entityAddr + offsets::m_iTeamNum);
                                    ent.lifeState = mem.Read<int>(entityAddr + offsets::m_lifeState);
                                    ent.origin = mem.Read<Vector3>(entityAddr + offsets::m_vecOrigin);

                                    if (ent.health <= 0 || ent.lifeState != 0 || ent.health > 1000) continue; 
                                    
                                    currentFrameAliveCount++;
                                    ImU32 color = IM_COL32(255, 255, 255, 255);
                                    
                                    Vector3 headPos = ent.origin;
                                    headPos.z += 75.0f;

                                    Vector2 screenBottom, screenTop;

                                    if (WorldToScreen(ent.origin, screenBottom, matrix, (int)overlay.GetWidth(), (int)overlay.GetHeight()) &&
                                        WorldToScreen(headPos, screenTop, matrix, (int)overlay.GetWidth(), (int)overlay.GetHeight())) {
                                        
                                        float height = screenBottom.y - screenTop.y;
                                        float width = height / 2.0f;

                                        drawList->AddRect(
                                            { screenTop.x - (width / 2.0f), screenTop.y },
                                            { screenTop.x + (width / 2.0f), screenBottom.y },
                                            color,
                                            0.0f, 0, 2.0f
                                        );
                                    }
                                }
                                aliveCount = currentFrameAliveCount;
                            }
                        }
                    }
                }
            }
            ImGui::End();

            if (g_ShowMenu) {
                if (ImGui::Begin("TF2 64-bit Internal", &g_ShowMenu)) {
                    ImGui::Checkbox("Enable ESP Boxes", &g_ShowESP);
                    ImGui::Separator();
                    ImGui::Text("Entities Alive: %d", aliveCount);
                    ImGui::Text("Press INSERT to toggle menu");
                }
                ImGui::End();
            }

            // Throttled Debug: Verify matrix values in console
            if (frameCount++ % 1000 == 0) {
                const float* rawMatrix = reinterpret_cast<const float*>(&matrix);
                std::cout << "[DEBUG] Matrix[0]: " << rawMatrix[0] 
                          << " | Matrix[15]: " << rawMatrix[15] 
                          << " | Scanning entities..." << std::endl;
            }

            // Rendering ImGui
            ImGui::Render();
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

            overlay.EndRender(); // Usually presents the target
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    } catch (const std::runtime_error& e) {
        std::cerr << "Runtime Error: " << e.what() << std::endl;
        system("pause");
        return 1;
    }
    return 0;
}
