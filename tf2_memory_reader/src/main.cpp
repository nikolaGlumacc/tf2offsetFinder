#include <iostream>
#include <thread>
#include <vector>
#include <chrono>
#include <cmath>
#include "memory/memory.h"
#include <fstream>
#include "memory/scanner.h"
#include "overlay/overlay.h"
#include "math/w2s.h"
#include "tf2/offsets.h"
#include "tf2/entity.h"

#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_dx11.h>

bool g_ShowESP  = true;
bool g_ShowMenu = true;

bool LooksLikeViewMatrix(const float* m)
{
    auto finite = [](float f){ return std::isfinite(f) && f == f; };
    for (int i = 0; i < 16; ++i)
        if (!finite(m[i])) return false;
    if (std::fabsf(m[3])        > 0.01f) return false;
    if (std::fabsf(m[7])        > 0.01f) return false;
    if (std::fabsf(m[15] - 1.f) > 0.05f) return false;
    if (std::fabsf(m[0])        < 0.01f) return false;
    if (std::fabsf(m[5])        < 0.01f) return false;
    if (std::fabsf(m[0])        > 100.f) return false;
    if (std::fabsf(m[5])        > 100.f) return false;
    float tx = m[12], ty = m[13], tz = m[14];
    if (tx == 0.f && ty == 0.f && tz == 0.f) return false;
    return true;
}

// Hardcoded from brute-force scan last run
static constexpr uintptr_t kViewMatrixOffset = 0x393f0c;

int main()
{
    Memory mem;
    std::cout << "--- TF2 64-bit Memory Reader & Overlay ---" << std::endl;
    std::cout << "Waiting for tf_win64.exe..." << std::endl;

    while (!mem.Attach("tf_win64.exe"))
        std::this_thread::sleep_for(std::chrono::milliseconds(200));

    std::cout << "[+] Attached!" << std::endl;

    try {
        uintptr_t clientBase = mem.GetModuleBase("client.dll");
        uint32_t  clientSize = mem.GetModuleSize("client.dll");
        uintptr_t engineBase = mem.GetModuleBase("engine.dll");

        if (!clientBase) throw std::runtime_error("client.dll not found.");
        if (!engineBase) throw std::runtime_error("engine.dll not found.");

        std::vector<uint8_t> clientDump(clientSize);
        if (!mem.ReadBytes(clientBase, clientDump.data(), clientSize))
            throw std::runtime_error("Failed to read client.dll.");

        // Pattern scan entity list + local player
        uintptr_t foundEntList     = offsets::dwEntityList;
        uintptr_t foundLocalPlayer = offsets::dwLocalPlayer;

        {
            uintptr_t inst = PatternScanner::FindPattern(clientDump,
                "48 8B 0D ? ? ? ? 48 8B 01 48 FF 60 18");
            if (inst)
                foundEntList = PatternScanner::ResolveRIP(mem, clientBase + inst, 3, 7) - clientBase;
        }
        {
            uintptr_t inst = PatternScanner::FindPattern(clientDump,
                "48 8B 0D ? ? ? ? 48 85 C9 74 06 48 8B 01 FF 50 20");
            if (inst)
                foundLocalPlayer = PatternScanner::ResolveRIP(mem, clientBase + inst, 3, 7) - clientBase;
        }

        clientDump.clear();

        std::cout << "[+] entList=0x"     << std::hex << foundEntList
                  << " localPlayer=0x"   << foundLocalPlayer
                  << " viewMatrix=0x"    << kViewMatrixOffset << std::dec << std::endl;

        // ----------------------------------------------------------------
        // ENTITY DIAGNOSTIC
        // Read the first 10 entity slots and print raw values so we can
        // see what offsets are actually correct.
        // ----------------------------------------------------------------
        std::cout << "\n=== ENTITY DIAGNOSTIC ===" << std::endl;

        uintptr_t localPlayerPtr = mem.Read<uintptr_t>(clientBase + foundLocalPlayer);
        std::cout << "[DBG] localPlayerPtr = 0x" << std::hex << localPlayerPtr << std::dec << std::endl;

        // Print local player raw bytes to help find health/team/lifeState
        if (localPlayerPtr > 0x10000)
        {
            std::cout << "\n[DBG] Local player raw offsets:" << std::endl;
            // Print health candidates (int) at various offsets
            for (int off = 0xF0; off <= 0x140; off += 4)
            {
                int val = mem.Read<int>(localPlayerPtr + off);
                if (val > 0 && val <= 1000)
                    std::cout << "  [0x" << std::hex << off << "] int=" << std::dec << val
                              << "  (possible health/team/class?)" << std::endl;
            }

            // Print lifeState candidates (byte) near health
            std::cout << "\n[DBG] Byte values near 0x100-0x140:" << std::endl;
            for (int off = 0xF0; off <= 0x140; off += 1)
            {
                uint8_t val = mem.Read<uint8_t>(localPlayerPtr + off);
                if (val == 0 || val == 1 || val == 2)
                    std::cout << "  [0x" << std::hex << off << "] byte=" << std::dec << (int)val << std::endl;
            }

            // Print origin candidates (3 consecutive floats, plausible world coords)
            std::cout << "\n[DBG] Scanning for origin (3 floats, world coords):" << std::endl;
            for (int off = 0x100; off <= 0x200; off += 4)
            {
                float x = mem.Read<float>(localPlayerPtr + off + 0);
                float y = mem.Read<float>(localPlayerPtr + off + 4);
                float z = mem.Read<float>(localPlayerPtr + off + 8);
                if (std::isfinite(x) && std::isfinite(y) && std::isfinite(z) &&
                    std::fabsf(x) > 10.f && std::fabsf(x) < 10000.f &&
                    std::fabsf(y) > 10.f && std::fabsf(y) < 10000.f &&
                    std::fabsf(z) > -500.f && std::fabsf(z) < 5000.f &&
                    // All three should be non-zero
                    !(x == 0.f && y == 0.f))
                {
                    std::cout << "  [0x" << std::hex << off << "] ("
                              << x << ", " << y << ", " << z << ")" << std::dec << std::endl;
                }
            }
        }

        // Now check the entity list itself
        std::cout << "\n[DBG] Entity list pointer: 0x" << std::hex
                  << mem.Read<uintptr_t>(clientBase + foundEntList) << std::dec << std::endl;

        uintptr_t entListPtr = mem.Read<uintptr_t>(clientBase + foundEntList);
        std::cout << "\n[DBG] First 10 entity slots (stride 0x10, 0x18, 0x20):" << std::endl;

        for (int stride : {0x10, 0x18, 0x20})
        {
            std::cout << "\n  -- Stride 0x" << std::hex << stride << " --" << std::dec << std::endl;
            for (int i = 1; i <= 6; ++i)
            {
                uintptr_t addr = mem.Read<uintptr_t>(entListPtr + i * stride);
                if (addr < 0x10000 || addr > 0x7FFFFFFFFFFFFull)
                {
                    std::cout << "  slot[" << i << "] = 0x" << std::hex << addr
                              << " (invalid)" << std::dec << std::endl;
                    continue;
                }

                int  health    = mem.Read<int>    (addr + offsets::m_iHealth);
                int  team      = mem.Read<int>    (addr + offsets::m_iTeamNum);
                uint8_t life   = mem.Read<uint8_t>(addr + offsets::m_lifeState);
                float ox       = mem.Read<float>  (addr + offsets::m_vecOrigin + 0);
                float oy       = mem.Read<float>  (addr + offsets::m_vecOrigin + 4);
                float oz       = mem.Read<float>  (addr + offsets::m_vecOrigin + 8);

                std::cout << "  slot[" << i << "] addr=0x" << std::hex << addr << std::dec
                          << " hp=" << health << " team=" << team
                          << " life=" << (int)life
                          << " pos=(" << ox << "," << oy << "," << oz << ")"
                          << std::endl;
            }
        }

        std::cout << "=== END ENTITY DIAGNOSTIC ===\n" << std::endl;

        // ----------------------------------------------------------------
        // Overlay & ImGui
        // ----------------------------------------------------------------
        Overlay overlay;
        if (!overlay.Setup("Team Fortress 2"))
            throw std::runtime_error("Overlay setup failed.");

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO(); (void)io;
        ImGui::StyleColorsDark();

        ImGui_ImplWin32_Init(overlay.GetHwnd());
        ImGui_ImplDX11_Init(overlay.GetDevice(), overlay.GetDeviceContext());
        io.DisplaySize = ImVec2((float)overlay.GetWidth(), (float)overlay.GetHeight());

        std::cout << "[*] Render loop starting..." << std::endl;

        int frameCount = 0;
        int aliveCount = 0;

        while (true)
        {
            uintptr_t localPlayerPtr2 = mem.Read<uintptr_t>(clientBase + foundLocalPlayer);
            bool lpValid = (localPlayerPtr2 > 0x10000 && localPlayerPtr2 < 0x7FFFFFFFFFFFFull);

            ViewMatrix matrix{};
            bool matrixValid = false;
            {
                matrix      = mem.Read<ViewMatrix>(engineBase + kViewMatrixOffset);
                matrixValid = LooksLikeViewMatrix(matrix.matrix);
            }

            int currentAlive = 0;
            struct BoxInfo { float sx, sy, bx, by; };
            static BoxInfo boxes[33];

            if (g_ShowESP && matrixValid && lpValid)
            {
                uintptr_t entList2 = mem.Read<uintptr_t>(clientBase + foundEntList);
                if (entList2 > 0x10000)
                {
                    for (int i = 1; i <= 32; ++i)
                    {
                        uintptr_t entityAddr = mem.Read<uintptr_t>(
                            entList2 + (uintptr_t)(i * (int)offsets::kEntityStride));

                        if (!entityAddr || entityAddr == localPlayerPtr2) continue;
                        if (entityAddr < 0x10000 || entityAddr > 0x7FFFFFFFFFFFFull) continue;

                        int     lifeState = mem.Read<uint8_t>(entityAddr + offsets::m_lifeState);
                        int     health    = mem.Read<int>    (entityAddr + offsets::m_iHealth);
                        Vector3 origin    = mem.Read<Vector3>(entityAddr + offsets::m_vecOrigin);

                        if (lifeState != 0)               continue;
                        if (health <= 0 || health > 1000) continue;

                        float ox = origin.x, oy = origin.y, oz = origin.z;
                        if (ox == 0.f && oy == 0.f && oz == 0.f) continue;
                        if (ox < -32768.f || ox > 32768.f)       continue;
                        if (oy < -32768.f || oy > 32768.f)       continue;
                        if (oz < -32768.f || oz > 32768.f)       continue;

                        Vector3 headPos = { ox, oy, oz + 75.f };
                        Vector2 screenFeet, screenHead;

                        if (WorldToScreen(origin,  screenFeet, matrix, overlay.GetWidth(), overlay.GetHeight()) &&
                            WorldToScreen(headPos, screenHead, matrix, overlay.GetWidth(), overlay.GetHeight()))
                        {
                            if (currentAlive < 32)
                                boxes[currentAlive] = { screenHead.x, screenHead.y,
                                                        screenFeet.x, screenFeet.y };
                            ++currentAlive;
                        }
                    }
                }
            }
            aliveCount = currentAlive;

            overlay.SetClickThrough(!g_ShowMenu);
            overlay.StartRender();

            ImGui_ImplDX11_NewFrame();
            ImGui_ImplWin32_NewFrame();
            ImGui::NewFrame();

            if (ImGui::IsKeyPressed(ImGuiKey_Insert, false))
                g_ShowMenu = !g_ShowMenu;

            const ImGuiViewport* vp = ImGui::GetMainViewport();
            ImGui::SetNextWindowPos(vp->Pos);
            ImGui::SetNextWindowSize(vp->Size);
            ImGui::SetNextWindowBgAlpha(0.f);

            ImGuiWindowFlags wf = ImGuiWindowFlags_NoDecoration
                                | ImGuiWindowFlags_NoInputs
                                | ImGuiWindowFlags_NoMove
                                | ImGuiWindowFlags_NoResize
                                | ImGuiWindowFlags_NoSavedSettings
                                | ImGuiWindowFlags_NoBringToFrontOnFocus;

            if (ImGui::Begin("##overlay", nullptr, wf))
            {
                ImDrawList* dl = ImGui::GetWindowDrawList();

                dl->AddRectFilled({5,5},{15,15},
                    foundEntList ? IM_COL32(0,255,0,255) : IM_COL32(255,0,0,255));
                dl->AddRectFilled({20,5},{30,15},
                    matrixValid  ? IM_COL32(0,0,255,255) : IM_COL32(255,165,0,255));
                dl->AddRectFilled({35,5},{45,15},
                    lpValid      ? IM_COL32(0,255,0,255) : IM_COL32(255,0,0,255));

                for (int i = 0; i < aliveCount && i < 32; ++i)
                {
                    float sx = boxes[i].sx, sy = boxes[i].sy;
                    float bx = boxes[i].bx, by = boxes[i].by;
                    float h  = by - sy;
                    float w  = h / 2.f;
                    if (h < 5.f || h > 2000.f) continue;
                    dl->AddRect({sx - w/2.f, sy}, {sx + w/2.f, by},
                                IM_COL32(255,255,255,255), 0.f, 0, 2.f);
                }
            }
            ImGui::End();

            if (g_ShowMenu)
            {
                if (ImGui::Begin("TF2 64-bit Internal", &g_ShowMenu))
                {
                    ImGui::Checkbox("Enable ESP Boxes", &g_ShowESP);
                    ImGui::Separator();
                    ImGui::Text("Entities alive : %d", aliveCount);
                    ImGui::Text("MatValid       : %s", matrixValid ? "yes" : "no");
                    ImGui::Text("LP ptr         : 0x%llX", (unsigned long long)localPlayerPtr2);
                    ImGui::Text("INSERT = toggle menu");
                }
                ImGui::End();
            }

            if (frameCount++ % 600 == 0)
            {
                std::cout << "[LIVE] LP=0x" << std::hex << localPlayerPtr2
                          << " alive=" << std::dec << aliveCount
                          << " matOK=" << matrixValid << std::endl;
            }

            ImGui::Render();
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
            overlay.EndRender();

            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }
    catch (const std::exception& e)
    {
        std::cerr << "Fatal: " << e.what() << std::endl;
        system("pause");
        return 1;
    }
    return 0;
}