// Render the production corner shader on a surfaceless EGL context.
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <cmath>
#include <chrono>
#include <algorithm>
#include <vector>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

void require(bool ok, const std::string &message)
{
    if (!ok) throw std::runtime_error(message);
}

std::string source(const std::filesystem::path &path)
{
    std::ifstream file(path);
    require(file.good(), "Missing shader: " + path.string());
    std::string result, line;
    while (std::getline(file, line)) {
        if (line.starts_with("#include \"")) {
            const auto end = line.find('"', 10);
            result += source(path.parent_path() / line.substr(10, end - 10));
        } else result += line + '\n';
    }
    return result;
}

GLuint compile(GLenum type, const std::string &text)
{
    GLuint shader = glCreateShader(type);
    const char *data = text.c_str();
    glShaderSource(shader, 1, &data, nullptr);
    glCompileShader(shader);
    GLint ok;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    char log[4096]{};
    glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
    require(ok, log);
    return shader;
}

int main(int argc, char **argv) try
{
    const bool benchmark = argc == 3 && std::string(argv[2]) == "--benchmark";
    require(argc == 2 || benchmark, "Pass the production shader directory [--benchmark]");
    auto getDisplay = reinterpret_cast<PFNEGLGETPLATFORMDISPLAYEXTPROC>(eglGetProcAddress("eglGetPlatformDisplayEXT"));
    require(getDisplay, "Surfaceless EGL unavailable");
    EGLDisplay display = getDisplay(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr);
    require(eglInitialize(display, nullptr, nullptr), "EGL initialization failed");
    const EGLint attributes[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_NONE};
    EGLConfig config;
    EGLint count;
    require(eglChooseConfig(display, attributes, &config, 1, &count) && count, "No RGBA EGL config");
    const EGLint surfaceAttributes[] = {EGL_WIDTH, benchmark ? 1280 : 1, EGL_HEIGHT, benchmark ? 720 : 1, EGL_NONE};
    EGLSurface surface = eglCreatePbufferSurface(display, config, surfaceAttributes);
    const EGLint contextAttributes[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    eglBindAPI(EGL_OPENGL_ES_API);
    EGLContext context = eglCreateContext(display, config, EGL_NO_CONTEXT, contextAttributes);
    require(eglMakeCurrent(display, surface, surface, context), "EGL context failed");
    GLuint program = glCreateProgram();
    glAttachShader(program, compile(GL_VERTEX_SHADER,
        "attribute vec2 position; void main(){gl_Position=vec4(position,0.0,1.0);}"));
    glAttachShader(program, compile(GL_FRAGMENT_SHADER,
        "precision highp float;\n" + source(std::filesystem::path(argv[1]) / "shapecorners.glsl") +
        "\nuniform vec4 testTex; uniform vec4 testShadow; uniform vec2 testPoint;\n"
        "uniform bool computeShadow; uniform int bench;\n"
        "void main(){\n"
        "    if(bench>0){ vec2 uv=gl_FragCoord.xy/windowSize; vec4 base=texture2D(sampler,uv);\n"
        "        gl_FragColor=bench==1 ? base : run(uv,base); return; }\n"
        "    vec4 shadow = computeShadow ? getNativeShadow(testPoint, radius, testTex) : testShadow;\n"
        "    gl_FragColor = shapeCorner(testPoint,testTex,vec2(0.0),0.0,shadow);\n"
        "}"));
    glLinkProgram(program);
    GLint linked;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    require(linked, "Shader link failed");
    glUseProgram(program);
    const GLfloat triangle[] = {-1, -1, 3, -1, -1, 3};
    GLint position = glGetAttribLocation(program, "position");
    glEnableVertexAttribArray(position);
    glVertexAttribPointer(position, 2, GL_FLOAT, GL_FALSE, 0, triangle);
    auto uniform = [&](const char *name) { return glGetUniformLocation(program, name); };
    glUniform2f(uniform("windowSize"), 100, 100);
    glUniform2f(uniform("windowTopLeft"), 10, 10);
    glUniform2f(uniform("testPoint"), 1, 0);
    glUniform4f(uniform("testTex"), .1F, .05F, .025F, .25F);
    auto checkPixel = [&](float r, float g, float b, float a) {
        glDrawArrays(GL_TRIANGLES, 0, 3);
        unsigned char pixel[4]{};
        glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
        const float expected[] = {r, g, b, a};
        for (int i = 0; i < 4; ++i) {
            require(std::abs(pixel[i] - std::round(expected[i] * 255)) <= 2,
                    "Shader channel " + std::to_string(i) + ": got " + std::to_string(pixel[i]) +
                    ", expected " + std::to_string(std::round(expected[i] * 255)));
        }
        require(glGetError() == GL_NO_ERROR, "OpenGL error");
    };
    for (const std::string layer : {"outline", "secondOutline"}) {
        glUniform1f(uniform((layer + "Thickness").c_str()), 2);
        glUniform4f(uniform((layer + "Color1").c_str()), 1, 0, 0, .5F);
        glUniform4f(uniform((layer + "Color2").c_str()), 1, 0, 0, .5F);
        checkPixel(.55F, .025F, .0125F, .625F);
        glUniform4f(uniform("testTex"), .4F, .2F, .1F, 1);
        checkPixel(.7F, .1F, .05F, 1);
        glUniform4f(uniform("testTex"), .1F, .05F, .025F, .25F);
        glUniform1f(uniform((layer + "Thickness").c_str()), 0);
    }
    glUniform2f(uniform("testPoint"), -1, 0);
    glUniform1f(uniform("outerOutlineThickness"), 2);
    glUniform4f(uniform("outerOutlineColor1"), 1, 0, 0, .5F);
    glUniform4f(uniform("outerOutlineColor2"), 1, 0, 0, .5F);
    glUniform4f(uniform("testShadow"), .05F, .05F, .05F, .1F);
    checkPixel(.525F, .025F, .025F, .55F);

    // Windows with no decoration shadow must fade RGB and alpha together.
    glUniform1f(uniform("outerOutlineThickness"), 0);
    glUniform1f(uniform("radius"), 24);
    glUniform1i(uniform("computeShadow"), 1);
    glUniform4f(uniform("testTex"), .4F, .2F, .1F, 1);
    glUniform2f(uniform("windowTopLeft"), 0, 0);
    glUniform2f(uniform("windowExpandedSize"), 100, 100);
    glUniform2f(uniform("testPoint"), -.25F, 0);
    checkPixel(.1F, .05F, .025F, .25F);
    glUniform2f(uniform("testPoint"), -1, 0);
    checkPixel(0, 0, 0, 0);

    // With a decoration buffer, the clipped corner reuses KWin's premultiplied pixels.
    GLuint decorationTexture;
    glGenTextures(1, &decorationTexture);
    glBindTexture(GL_TEXTURE_2D, decorationTexture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    const unsigned char decoration[] = {13, 10, 7, 51};
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, decoration);
    glUniform2f(uniform("windowTopLeft"), 10, 10);
    glUniform2f(uniform("windowExpandedSize"), 120, 120);
    checkPixel(13 / 255.F, 10 / 255.F, 7 / 255.F, .2F);
    glUniform2f(uniform("windowExpandedSize"), 111, 120);
    glUniform2f(uniform("testPoint"), 101, 0);
    // The test shape uses the left edge. Probe the real shadow at a clipped
    // right margin with a point well outside that shape.
    checkPixel(0, 0, 0, 0);
    for (float scale : {1.F, 1.25F, 1.5F, 1.75F, 2.F}) {
        glUniform2f(uniform("windowExpandedSize"), 100*scale, 100*scale);
        glUniform2f(uniform("windowSize"), 100*scale, 100*scale);
        glUniform2f(uniform("windowTopLeft"), 0, 0);
        glUniform1f(uniform("radius"), 24*scale);
        glUniform2f(uniform("testPoint"), -.25F, 0);
        checkPixel(.1F, .05F, .025F, .25F);
    }
    if (benchmark) {
        std::cout << "Renderer: " << glGetString(GL_RENDERER) << " (1280x720, synchronized draws)\n";
        glUniform2f(uniform("windowExpandedSize"), 1280, 720);
        glUniform2f(uniform("windowSize"), 1280, 720);
        glUniform1f(uniform("radius"), 24);
        glUniform1f(uniform("outlineThickness"), 1);
        glViewport(0,0,1280,720);
        for (int mode : {1,2}) {
            glUniform1i(uniform("bench"), mode);
            std::vector<double> times;
            const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(2);
            for (int i = -15; i < 120 || std::chrono::steady_clock::now() < until; ++i) {
                const auto start = std::chrono::steady_clock::now();
                glDrawArrays(GL_TRIANGLES, 0, 3);
                glFinish();
                const auto elapsed = std::chrono::steady_clock::now() - start;
                if (i >= 0) times.push_back(std::chrono::duration<double,std::milli>(elapsed).count());
            }
            require(glGetError() == GL_NO_ERROR, "Benchmark rendering failed");
            std::sort(times.begin(), times.end());
            std::cout << (mode == 1 ? "Baseline" : "Rounded") << " median " << times[times.size()/2]
                      << " ms, p95 " << times[times.size()*95/100] << " ms (" << times.size() << " frames)\n";
        }
    }
    glDeleteTextures(1, &decorationTexture);
    eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroyContext(display, context);
    eglDestroySurface(display, surface);
    eglTerminate(display);
    std::cout << "Rendered outline alpha, transparent corners and native decoration tests passed\n";
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
