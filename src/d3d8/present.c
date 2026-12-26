/* OpenGL ES screen blit. ES 3.0 cannot blit a texture into the window surface the way the desktop build does
 * (d3d8.c dev_Present, launcher.c present), so the finished image is drawn as a fullscreen triangle with a
 * shader. Used by the game's Present and by the launcher's canvas. The source's row 0 is the frame's top, the
 * same layout the desktop clip-control path produces, so v is flipped once here (as filter.c does). */
#ifdef __ANDROID__
#include "d3d8.h"

static GLuint prog, vao, sampler;
static GLint u_src = -1;
static int state;  /* 0 = not tried, 1 = ready, -1 = failed */

static const char *vs_src =
    "#version 300 es\n"
    "precision highp float;\n"
    "out vec2 uv;\n"
    "void main() {\n"
    "    int id = gl_VertexID;\n"
    "    vec2 p = vec2(float((id << 1) & 2), float(id & 2));\n"
    "    uv = vec2(p.x, 1.0 - p.y);\n"
    "    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);\n"
    "}\n";

static const char *fs_src =
    "#version 300 es\n"
    "precision highp float;\n"
    "in vec2 uv;\n"
    "out vec4 col;\n"
    "uniform sampler2D src;\n"
    "void main() { col = vec4(texture(src, uv).rgb, 1.0); }\n";

static GLuint compile(GLenum type, const char *src, const char *what) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[800];
        glGetShaderInfoLog(s, sizeof log, NULL, log);
        rt_log("present: %s shader failed: %s", what, log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

static int present_init(void) {
    if (state) return state > 0;
    state = -1;
    GLuint vs = compile(GL_VERTEX_SHADER, vs_src, "vertex"), fs = compile(GL_FRAGMENT_SHADER, fs_src, "fragment");
    if (!vs || !fs) return 0;
    prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[800];
        glGetProgramInfoLog(prog, sizeof log, NULL, log);
        rt_log("present: link failed: %s", log);
        glDeleteProgram(prog);
        return 0;
    }
    u_src = glGetUniformLocation(prog, "src");
    glGenVertexArrays(1, &vao);
    glGenSamplers(1, &sampler);
    glSamplerParameteri(sampler, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glSamplerParameteri(sampler, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glSamplerParameteri(sampler, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glSamplerParameteri(sampler, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    state = 1;
    return 1;
}

void present_draw(GLuint tex, int x, int y, int w, int h) {
    if (w <= 0 || h <= 0 || !present_init()) return;
    GLint vp[4];
    glGetIntegerv(GL_VIEWPORT, vp);
    /* The DRAW binding goes to the window; the READ binding stays as Present left it (dev->fbo on the back
     * buffer), because res_snapshot_front and screenshot read it after this. */
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glViewport(x, y, w, h);
    glUseProgram(prog);
    glBindVertexArray(vao);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    glBindSampler(0, sampler);
    glUniform1i(u_src, 0);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindSampler(0, 0);
    glBindVertexArray(0);
    glUseProgram(0);
    glViewport(vp[0], vp[1], vp[2], vp[3]);
}
#endif /* __ANDROID__ */
