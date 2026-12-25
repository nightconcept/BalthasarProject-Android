// overlay.cpp - the F1 options overlay: Dear ImGui (third_party/imgui, tools/get_imgui.ps1) over the paused game,
// on the SDL_Renderer the game presents with. See overlay.h. Edits settings.h's options; the host applies them.
#include "overlay.h"
#include "menu_ui.h"
#include "settings.h"
#include "widext.h"
#include "touchpad.h"
#include "imgui.h"
#include "backends/imgui_impl_sdl2.h"
#include "backends/imgui_impl_sdlrenderer2.h"
#include "backends/imgui_impl_opengl3.h"
#ifdef CT_HAVE_VULKAN
#include "backends/imgui_impl_vulkan.h"
#include "present_vk.h"
#endif
#include <stdio.h>
#include <string.h>

static SDL_Window* g_win;
static CtPresenter* g_pr;
static SDL_Renderer* g_ren;
static int g_ok;
static int g_gl;                                           // the OpenGL backend (else SDL_Renderer)
static CtVk* g_vk;                                         // the Vulkan backend
#ifdef CT_HAVE_VULKAN
static PFN_vkVoidFunction vkLoader(const char* name, void* user) { return (PFN_vkVoidFunction)CtVkProc((CtVk*)user, name); }
#endif
static char g_backendName[160];
static SDL_GameController* g_ovPad;                       // the player's controller (field_pad.c's g_pad), or NULL
extern "C" void CtOverlaySelectTab(int tab) { CtMenuSelectTab(tab); }
extern "C" void CtOverlayOpened(void) { CtMenuOpened(); }

extern "C" int CtOverlayAvailable(void) { return g_ok; }

extern "C" int CtOverlayInit(CtPresenter* pr) {
  if (g_ok) return 1;
  SDL_Window* win = CtPresentWindow(pr);
  SDL_Renderer* ren = CtPresentSdlRenderer(pr);
  void* glc = CtPresentGlContext(pr);
  CtVk* vk = CtPresentVk(pr);
  if (!win || (!ren && !glc && !vk)) return 0;
  snprintf(g_backendName, sizeof g_backendName, "%s", CtPresentName(pr));
  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.IniFilename = NULL;                                   // the options live in ct_settings.ini, not imgui.ini
  // the fonts are drawn at the size they are shown at, from the window's (rebuilt when it changes: newFrame)
  { int ww = 0, wh = 0; SDL_GetWindowSize(win, &ww, &wh); CtMenuFontsBuild((float)ww, (float)wh); }
  bool ok;
#ifdef CT_HAVE_VULKAN
  if (vk) {
    CtVkInfo vi; CtVkInfoGet(vk, &vi);
    ImGui_ImplVulkan_InitInfo ii = {};
    ii.Instance = (VkInstance)vi.instance; ii.PhysicalDevice = (VkPhysicalDevice)vi.physicalDevice;
    ii.Device = (VkDevice)vi.device; ii.QueueFamily = vi.queueFamily; ii.Queue = (VkQueue)vi.queue;
    ii.DescriptorPool = (VkDescriptorPool)vi.descriptorPool; ii.RenderPass = (VkRenderPass)vi.renderPass;
    ii.MinImageCount = vi.minImageCount; ii.ImageCount = vi.imageCount; ii.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
    ok = ImGui_ImplSDL2_InitForVulkan(win) && ImGui_ImplVulkan_LoadFunctions(vkLoader, vk) && ImGui_ImplVulkan_Init(&ii);
  } else
#endif
  ok = glc ? (ImGui_ImplSDL2_InitForOpenGL(win, glc) && ImGui_ImplOpenGL3_Init("#version 330 core"))
           : (ImGui_ImplSDL2_InitForSDLRenderer(win, ren) && ImGui_ImplSDLRenderer2_Init(ren));
  if (!ok) { ImGui::DestroyContext(); return 0; }
  g_win = win; g_pr = pr; g_ren = ren; g_gl = glc != NULL; g_vk = vk; g_ok = 1;
  return 1;
}

extern "C" void CtOverlayShutdown(void) {
  if (!g_ok) return;
#ifdef CT_HAVE_VULKAN
  if (g_vk) ImGui_ImplVulkan_Shutdown(); else
#endif
  if (g_gl) ImGui_ImplOpenGL3_Shutdown(); else ImGui_ImplSDLRenderer2_Shutdown();
  ImGui_ImplSDL2_Shutdown(); ImGui::DestroyContext();
  g_ok = 0;
}

extern "C" void CtOverlaySetPad(SDL_GameController* pad) {
  g_ovPad = pad;
}

extern "C" int CtOverlayProcessEvent(const SDL_Event* e) {
  if (!g_ok) return 0;
  ImGui_ImplSDL2_ProcessEvent(e);
  return CtMenuEvent(e);
}

// A frame of ImGui: only draw lists. `cursor`: the menu is clicked, so the cursor is ImGui's; the game's frames leave it
// to the host, which hides it during play (field.c, hostCursorUpdate).
static void newFrame(bool cursor) {
  ImGuiIO& io = ImGui::GetIO();
  int ww = 0, wh = 0; SDL_GetWindowSize(g_win, &ww, &wh);
  if (ww > 0 && wh > 0 && CtMenuFontsStale((float)ww, (float)wh)) {   // the window changed: the letters at its size
    CtMenuFontsBuild((float)ww, (float)wh);
#ifdef CT_HAVE_VULKAN
    if (g_vk) ImGui_ImplVulkan_CreateFontsTexture(); else
#endif
    if (g_gl) { ImGui_ImplOpenGL3_DestroyFontsTexture(); ImGui_ImplOpenGL3_CreateFontsTexture(); }
    else { ImGui_ImplSDLRenderer2_DestroyFontsTexture(); ImGui_ImplSDLRenderer2_CreateFontsTexture(); }
  }
#ifdef CT_HAVE_VULKAN
  if (g_vk) ImGui_ImplVulkan_NewFrame(); else
#endif
  if (g_gl) ImGui_ImplOpenGL3_NewFrame(); else ImGui_ImplSDLRenderer2_NewFrame();
  if (cursor) io.ConfigFlags &= ~ImGuiConfigFlags_NoMouseCursorChange; else io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
  ImGui_ImplSDL2_NewFrame();
  ImGui::NewFrame();
}

static char g_note[32];
extern "C" int CtOverlayFrame(void) {
  if (!g_ok) return CT_OVL_CLOSE;
  newFrame(true);
  const char* padName = g_ovPad ? SDL_GameControllerName(g_ovPad) : NULL;
  CtMenuHost h; h.padName = padName ? padName : ""; h.drawnWith = g_backendName; h.picture = CtPresentTexture(g_pr);
  int ch = CtMenuFrame(ImGui::GetForegroundDrawList(), &h);
  if (g_note[0]) CtMenuNote(ImGui::GetForegroundDrawList(), g_note, false, true);   // ("Saved to slot 1")
  ImGui::Render();
  return ch;
}

static uint32_t g_padHeld;
extern "C" void CtOverlaySetPadHeld(uint32_t buttons) { g_padHeld = buttons; }
extern "C" void CtOverlaySetNote(const char* text) { snprintf(g_note, sizeof g_note, "%s", text ? text : ""); }

static void noticeDraw(const char* text) {
  const ImVec2 out = ImGui::GetIO().DisplaySize;
  ImFont* font = ImGui::GetFont();
  float fs = out.y / 30.0f; if (fs < 13.0f) fs = 13.0f;
  ImVec2 ts = font->CalcTextSizeA(fs, FLT_MAX, 0.0f, text);
  if (ts.x > out.x * 0.9f) { fs *= out.x * 0.9f / ts.x; ts = font->CalcTextSizeA(fs, FLT_MAX, 0.0f, text); }
  const float pad = fs * 0.6f, x = (out.x - ts.x) / 2, y = fs + pad;
  ImDrawList* dl = ImGui::GetForegroundDrawList();
  dl->AddRectFilled(ImVec2(x - pad, y - pad), ImVec2(x + ts.x + pad, y + ts.y + pad), IM_COL32(20, 20, 28, 220), pad * 0.5f);
  dl->AddText(font, fs, ImVec2(x, y), IM_COL32(255, 255, 255, 255), text);
}

static void touchDraw(const CtTouchDraw* d) {
  ImDrawList* dl = ImGui::GetForegroundDrawList();
  float a = d->alpha;
  ImU32 fill = IM_COL32(40, 40, 48, (int)(170 * a)), fillOn = IM_COL32(230, 230, 240, (int)(200 * a));
  ImU32 edge = IM_COL32(255, 255, 255, (int)(220 * a)), text = IM_COL32(255, 255, 255, (int)(255 * a));
  ImU32 textOn = IM_COL32(20, 20, 24, (int)(255 * a));
  ImFont* font = ImGui::GetFont();
  // the layout is in drawable pixels; ImGui draws in the window's units (the same on Android, not on a high-DPI desktop)
  const ImGuiIO& io = ImGui::GetIO();
  float sx = d->outW > 0 ? io.DisplaySize.x / d->outW : 1.0f, sy = d->outH > 0 ? io.DisplaySize.y / d->outH : 1.0f;
  for (int i = 0; i < d->n; i++) {
    CtTouchControl sc = d->c[i];
    sc.x *= sx; sc.y *= sy; sc.w *= sx; sc.h *= sy;
    const CtTouchControl* c = &sc;
    ImVec2 ctr(c->x, c->y);
    if (c->shape == CT_TOUCH_SHAPE_DPAD) {                 // a plus: four arms, each lit while its direction is held
      float r = c->w / 2, t = r / 3;
      dl->AddCircleFilled(ctr, r, IM_COL32(40, 40, 48, (int)(70 * a)), 48);
      struct { int btn; float x0, y0, x1, y1; } arm[4] = {
        { CT_BTN_UP, -t, -r, t, -t }, { CT_BTN_DOWN, -t, t, t, r }, { CT_BTN_LEFT, -r, -t, -t, t }, { CT_BTN_RIGHT, t, -t, r, t } };
      dl->AddRectFilled(ImVec2(ctr.x - t, ctr.y - t), ImVec2(ctr.x + t, ctr.y + t), fill);
      for (int k = 0; k < 4; k++) {
        int on = (d->dpadDirs >> arm[k].btn) & 1;
        ImVec2 p0(ctr.x + arm[k].x0, ctr.y + arm[k].y0), p1(ctr.x + arm[k].x1, ctr.y + arm[k].y1);
        dl->AddRectFilled(p0, p1, on ? fillOn : fill, t * 0.25f);
        dl->AddRect(p0, p1, edge, t * 0.25f, 0, 2.0f);
      }
      continue;
    }
    float fs = (c->shape == CT_TOUCH_SHAPE_CIRCLE ? c->w * 0.45f : c->h * 0.5f);
    if (c->shape == CT_TOUCH_SHAPE_CIRCLE) {
      dl->AddCircleFilled(ctr, c->w / 2, c->pressed ? fillOn : fill, 40);
      dl->AddCircle(ctr, c->w / 2, edge, 40, 2.0f);
    } else {
      ImVec2 p0(c->x - c->w / 2, c->y - c->h / 2), p1(c->x + c->w / 2, c->y + c->h / 2);
      dl->AddRectFilled(p0, p1, c->pressed ? fillOn : fill, c->h / 2);
      dl->AddRect(p0, p1, edge, c->h / 2, 0, 2.0f);
    }
    ImVec2 ts = font->CalcTextSizeA(fs, FLT_MAX, 0.0f, c->label);
    dl->AddText(font, fs, ImVec2(ctr.x - ts.x / 2, ctr.y - ts.y / 2), c->pressed ? textOn : text, c->label);
  }
}

// What is over the picture during play: the virtual gamepad or the button display, a notice, and the note (the game speed, when
// it changes). One frame of ImGui for them (no window, only the foreground draw list), so a picture hands the renderer one
// draw list however many of them show.
extern "C" void CtOverlayDraw(const CtTouchDraw* pad, const char* notice) {
  const bool p = pad && pad->n > 0, t = notice && *notice;
  const bool show = !p && CtSettingsGet()->showPad;        // (the touch controls take the button display's place)
  if (!g_ok || (!p && !t && !show && !g_note[0])) return;
  newFrame(false);
  ImDrawList* dl = ImGui::GetForegroundDrawList();
  if (p) touchDraw(pad);
  if (t) noticeDraw(notice);
  if (show) CtMenuPadDisplay(dl, g_padHeld);
  if (g_note[0]) CtMenuNote(dl, g_note, p, false);
  ImGui::Render();
  CtOverlayRender();
}

extern "C" void CtOverlayRender(void) {
  if (!g_ok) return;
#ifdef CT_HAVE_VULKAN
  if (g_vk) { VkCommandBuffer c = (VkCommandBuffer)CtVkCommandBuffer(g_vk);
             if (c) ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), c); return; }
#endif
  if (g_gl) ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
  else ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData(), g_ren);
}
