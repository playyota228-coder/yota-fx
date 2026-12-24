// Pad background: the dusk scene from mock/index.html as a GLSL 1.10 fragment shader.
// Drawn with raw GL at the start of onNanoDisplay (NanoVG defers its own drawing to endFrame,
// so everything drawn with NanoVG lands on top). Needs <windows.h> and the DGL OpenGL headers first.
#pragma once
#include <cstdio>

namespace yhui {

class PadShader {
 public:
  struct Uniforms {
    float t, haze, space, bypass, level;
  };

  bool failed() const { return state == kFailed; }

  // x, y, w, h: pad rect in physical pixels, GL origin (bottom-left). s: physical pixels per logical pixel.
  // Returns false when the shader is not available (the caller draws a fallback).
  bool draw(int x, int y, int w, int h, float s, const Uniforms& u) {
    if (state == kNone) init();
    if (state != kReady || w <= 0 || h <= 0) return false;

    GLint vp[4];
    glGetIntegerv(GL_VIEWPORT, vp);
    const GLboolean blend = glIsEnabled(GL_BLEND), cull = glIsEnabled(GL_CULL_FACE),
                    scis = glIsEnabled(GL_SCISSOR_TEST), sten = glIsEnabled(GL_STENCIL_TEST),
                    depth = glIsEnabled(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_DEPTH_TEST);
    glViewport(x, y, w, h);

    f.UseProgram(prog);
    f.Uniform2f(uO, (float)x, (float)y);
    f.Uniform2f(uR, (float)w, (float)h);
    f.Uniform1f(uS, s);
    f.Uniform1f(uT, u.t);
    f.Uniform1f(uHZ, u.haze);
    f.Uniform1f(uSP, u.space);
    f.Uniform1f(uBY, u.bypass);
    f.Uniform1f(uLV, u.level);
    glRectf(-1.f, -1.f, 1.f, 1.f);   // fixed function quad, the vertex shader passes gl_Vertex through
    f.UseProgram(0);

    glViewport(vp[0], vp[1], vp[2], vp[3]);
    if (blend) glEnable(GL_BLEND);
    if (cull) glEnable(GL_CULL_FACE);
    if (scis) glEnable(GL_SCISSOR_TEST);
    if (sten) glEnable(GL_STENCIL_TEST);
    if (depth) glEnable(GL_DEPTH_TEST);
    return true;
  }
  // GL objects are left to die with the window's context: at destruction time another context may be current.

 private:
  enum { kNone, kReady, kFailed } state = kNone;

  struct Fns {
    PFNGLCREATESHADERPROC CreateShader = nullptr;
    PFNGLSHADERSOURCEPROC ShaderSource = nullptr;
    PFNGLCOMPILESHADERPROC CompileShader = nullptr;
    PFNGLGETSHADERIVPROC GetShaderiv = nullptr;
    PFNGLGETSHADERINFOLOGPROC GetShaderInfoLog = nullptr;
    PFNGLCREATEPROGRAMPROC CreateProgram = nullptr;
    PFNGLATTACHSHADERPROC AttachShader = nullptr;
    PFNGLLINKPROGRAMPROC LinkProgram = nullptr;
    PFNGLGETPROGRAMIVPROC GetProgramiv = nullptr;
    PFNGLUSEPROGRAMPROC UseProgram = nullptr;
    PFNGLGETUNIFORMLOCATIONPROC GetUniformLocation = nullptr;
    PFNGLUNIFORM1FPROC Uniform1f = nullptr;
    PFNGLUNIFORM2FPROC Uniform2f = nullptr;
    PFNGLDELETESHADERPROC DeleteShader = nullptr;
  } f;

  GLuint prog = 0;
  GLint uO = -1, uR = -1, uS = -1, uT = -1, uHZ = -1, uSP = -1, uBY = -1, uLV = -1;

  template <typename T>
  static bool load(T& fn, const char* name) {
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wcast-function-type"
#endif
    fn = (T)wglGetProcAddress(name);
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
    return fn != nullptr;
  }

  GLuint compile(GLenum type, const char* src) {
    const GLuint sh = f.CreateShader(type);
    f.ShaderSource(sh, 1, &src, nullptr);
    f.CompileShader(sh);
    GLint ok = 0;
    f.GetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
      char log[1024] = {};
      f.GetShaderInfoLog(sh, sizeof(log) - 1, nullptr, log);
      std::fprintf(stderr, "YotaHaze pad shader: %s\n", log);
      f.DeleteShader(sh);
      return 0;
    }
    return sh;
  }

  void init() {
    state = kFailed;
    const bool ok = load(f.CreateShader, "glCreateShader") && load(f.ShaderSource, "glShaderSource") &&
                    load(f.CompileShader, "glCompileShader") && load(f.GetShaderiv, "glGetShaderiv") &&
                    load(f.GetShaderInfoLog, "glGetShaderInfoLog") && load(f.CreateProgram, "glCreateProgram") &&
                    load(f.AttachShader, "glAttachShader") && load(f.LinkProgram, "glLinkProgram") &&
                    load(f.GetProgramiv, "glGetProgramiv") && load(f.UseProgram, "glUseProgram") &&
                    load(f.GetUniformLocation, "glGetUniformLocation") && load(f.Uniform1f, "glUniform1f") &&
                    load(f.Uniform2f, "glUniform2f") && load(f.DeleteShader, "glDeleteShader");
    if (!ok) return;
    while (glGetError() != GL_NO_ERROR) {}
    const GLuint vs = compile(GL_VERTEX_SHADER, kVert);
    const GLuint fs = compile(GL_FRAGMENT_SHADER, kFrag);
    if (!vs || !fs) return;
    prog = f.CreateProgram();
    f.AttachShader(prog, vs);
    f.AttachShader(prog, fs);
    f.LinkProgram(prog);
    f.DeleteShader(vs);
    f.DeleteShader(fs);
    GLint linked = 0;
    f.GetProgramiv(prog, GL_LINK_STATUS, &linked);
    if (!linked) return;
    uO = f.GetUniformLocation(prog, "O");
    uR = f.GetUniformLocation(prog, "R");
    uS = f.GetUniformLocation(prog, "S");
    uT = f.GetUniformLocation(prog, "T");
    uHZ = f.GetUniformLocation(prog, "HZ");
    uSP = f.GetUniformLocation(prog, "SP");
    uBY = f.GetUniformLocation(prog, "BY");
    uLV = f.GetUniformLocation(prog, "LV");
    if (glGetError() != GL_NO_ERROR) return;
    state = kReady;
  }

  static constexpr const char* kVert =
      "#version 110\n"
      "void main() { gl_Position = gl_Vertex; }\n";

  // Same scene as the mock: dusk horizon, sun with tape bands, water, drifting fog and stars (Space),
  // tape warble, grain, scanlines and fading colour (Haze). O: pad origin, R: pad size (physical px),
  // S: physical px per logical px, BY: bypass amount, LV: output level for the sun glow.
  static constexpr const char* kFrag =
      "#version 110\n"
      "uniform vec2 O; uniform vec2 R; uniform float S, T, HZ, SP, BY, LV;\n"
      "float h1(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }\n"
      "float n2(vec2 p) { vec2 i = floor(p); vec2 f = fract(p); vec2 u = f * f * (3.0 - 2.0 * f);\n"
      "  return mix(mix(h1(i), h1(i + vec2(1.0, 0.0)), u.x), mix(h1(i + vec2(0.0, 1.0)), h1(i + vec2(1.0, 1.0)), u.x), u.y); }\n"
      "float fbm(vec2 p) { float v = 0.0; float a = 0.5;\n"
      "  for (int i = 0; i < 5; i++) { v += a * n2(p); p *= 2.03; a *= 0.5; } return v; }\n"
      "void main() {\n"
      "  vec2 px = gl_FragCoord.xy - O; vec2 lp = px / S; vec2 uv = px / R; float asp = R.x / R.y;\n"
      "  uv.x += (n2(vec2(uv.y * 5.0, T * 0.7)) - 0.5) * 0.016 * HZ;\n"
      "  float hz = 0.30;\n"
      "  vec3 top = vec3(0.045, 0.035, 0.11); vec3 mid = vec3(0.20, 0.10, 0.28); vec3 hor = vec3(1.0, 0.60, 0.46);\n"
      "  vec3 c = mix(mid, top, smoothstep(hz, 1.0, uv.y));\n"
      "  c = mix(hor * 0.95, c, smoothstep(hz - 0.01, hz + 0.30, uv.y));\n"
      "  vec2 sp = vec2(0.5, hz + 0.085); float d = length((uv - sp) * vec2(asp, 1.0));\n"
      "  float disc = smoothstep(0.105, 0.1, d) * step(hz, uv.y);\n"
      "  float bands = step(0.5, fract((uv.y - hz) * 46.0));\n"
      "  disc *= mix(1.0, bands, smoothstep(hz + 0.09, hz, uv.y));\n"
      "  c += vec3(1.0, 0.56, 0.46) * exp(-d * 5.5) * (0.5 + 0.22 * LV);\n"
      "  c = mix(c, mix(vec3(1.0, 0.86, 0.62), vec3(1.0, 0.45, 0.55), smoothstep(hz + 0.18, hz, uv.y)), disc);\n"
      "  if (uv.y < hz) {\n"
      "    float k = (hz - uv.y) / hz;\n"
      "    vec3 w = mix(vec3(0.23, 0.11, 0.25), vec3(0.035, 0.03, 0.07), pow(k, 0.6));\n"
      "    float rip = 0.5 + 0.5 * sin(uv.y * 260.0 / (k + 0.15) + T * 2.0 + n2(uv * vec2(20.0, 60.0)) * 5.0);\n"
      "    float rf = exp(-abs(uv.x - 0.5) * (9.0 + k * 18.0)) * rip;\n"
      "    c = w + vec3(1.0, 0.55, 0.47) * rf * 0.5 * (1.0 - k);\n"
      "  }\n"
      "  float f = fbm(vec2(uv.x * 2.6 + T * 0.035, uv.y * 5.5 - T * 0.015));\n"
      "  float f2 = fbm(vec2(uv.x * 1.3 - T * 0.02, uv.y * 2.8 + 3.0));\n"
      "  float fog = smoothstep(0.45, 0.95, f * 0.65 + f2 * 0.6) * (exp(-abs(uv.y - hz) * 3.2) + 0.25 * SP);\n"
      "  c += vec3(0.95, 0.62, 0.78) * fog * (0.12 + 0.55 * SP);\n"
      "  vec2 g = uv * vec2(asp, 1.0) * 70.0; vec2 gi = floor(g); float s = h1(gi);\n"
      "  float st = step(0.982, s) * smoothstep(0.45, 0.0, length(fract(g) - 0.5)) * (0.55 + 0.45 * sin(T * 2.0 + s * 60.0))\n"
      "           * smoothstep(hz + 0.12, 0.95, uv.y);\n"
      "  c += vec3(0.92, 0.9, 1.0) * st * (0.25 + 1.1 * SP);\n"
      "  float l = dot(c, vec3(0.299, 0.587, 0.114));\n"
      "  c = mix(c, vec3(l) * vec3(1.08, 0.96, 0.86) + 0.03, HZ * 0.32);\n"
      "  c += (h1(floor(lp * 1.5) + fract(T) * 91.0) - 0.5) * (0.018 + 0.06 * HZ);\n"
      "  c *= 1.0 - HZ * 0.06 * (0.5 + 0.5 * sin(lp.y * 2.1));\n"
      "  vec2 v = uv - 0.5; c *= 1.0 - dot(v, v) * 0.85;\n"
      "  float g2 = dot(c, vec3(0.299, 0.587, 0.114));\n"
      "  c = mix(c, vec3(g2) * vec3(0.9, 0.88, 1.0) * 0.6, BY);\n"
      "  gl_FragColor = vec4(c, 1.0);\n"
      "}\n";
};

}  // namespace yhui
