#define _HAS_STD_BYTE 0
#define WIN32_LEAN_AND_MEAN

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <stb_image.h>
#include <stb_image_write.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/gtc/quaternion.hpp>

#include <shader.hpp>
#include <camera.hpp>
#include <model.hpp>
#include <json_parser.hpp>
#include <celestialbody.hpp>
#include <filesystem.hpp>
#include <functionsupport.hpp>
#include <ui.hpp>
#include <threads.hpp>
#include <trajectorysimulator.hpp>
#include <navigator.hpp>
#include <texturesave.hpp>
#include <callbacks.hpp>
#include <rocket.hpp>
#include <glmextension.hpp>
#include <load.hpp>
#include <texturecachemanager.hpp>
#include <soundmanager.hpp>
#include <renderfuncs.hpp>
#include <savefilesmanager.hpp>
#include <date.hpp>
#include <keymanager.hpp>
#include <collisions.hpp>

#include <atomic>
#include <cstdlib>
#include <cctype>
#include <iostream>
#include <random>
#include <functional>
#include <string>
#include <string_view>
#include <format>

//#include <sys/socket.h>
//#include <netinet/in.h>
//#include <arpa/inet.h>
//#include <unistd.h>
#include <cstring>
#include <thread>
#include <atomic>

struct SphereCollision;

void framebuffer_size_callback(GLFWwindow* window, int width, int height);
void window_pos_callback(GLFWwindow* window, int xpos, int ypos);
void mouse_callback(GLFWwindow* window, double xpos, double ypos);
void mouse_click_callback(GLFWwindow* window, int button, int action);
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset);
void processInput(GLFWwindow *window);
unsigned int genTexture(Texture texture, bool gamma_correction=false, bool sixteenFloat=false);
Image loadImage(char const * path, bool gamma_correction=false);
unsigned int loadCubemap(std::string path, std::string filename_start_text, vector<std::string> faces, bool gamma_correction, bool sixteenFloat=false);
void renderQuad();
void renderSphere(bool patches, unsigned int X_SEGMENTS=32, unsigned int Y_SEGMENTS=32);
glm::dvec3 renderSphereCollision(bool patches, unsigned int X_SEGMENTS=32, unsigned int Y_SEGMENTS=32, glm::uvec2 hitSegment=glm::uvec2(0), glm::dvec3 scale=glm::dvec3(0.0), glm::dvec3 rayDirection=glm::dvec3(0.0), glm::dvec3 rayOrigin=glm::dvec3(0.0), Texture heightTexture=Texture(0, 0, 0, 0), unsigned int planetIndex=0);

std::function<void(int&, unsigned int)> setTransferBody = [](int& bodyVar, unsigned int body)
{
    bodyVar = body;
};

std::function<void(CelestialBody& player, CelestialBody& earth)> tutorialCallback = [](CelestialBody& player, CelestialBody& earth)
{
    gameState.inTutorial = true;
    menuState.inMenu     = false;

    player.position = earth.position + glm::dvec3(0.0,    0.0, 10000000.0);
    player.velocity = earth.velocity + glm::dvec3(6308.0, 0.0, 0.0);;
};

// screen resolution
unsigned int SCR_WIDTH, SCR_HEIGHT;
glm::uvec2 screenResolution;

// last window resolution
unsigned int WIN_WIDTH, WIN_HEIGHT;
// last window position
unsigned int WIN_X, WIN_Y;

// max window size and coordinates
int MAX_WIN_WIDTH, MAX_WIN_HEIGHT, WORK_AREA_X_POS, WORK_AREA_Y_POS;

// monitor resolution
unsigned int MONITOR_WIDTH, MONITOR_HEIGHT;

// camera
Camera camera(glm::vec3(8.241306702279538e+09, 3.218946189282089e+07, -1.526005896490690e+11) / 10000.0f);
float lastX = (float)SCR_WIDTH / 2.0f;
float lastY = (float)SCR_HEIGHT / 2.0f;
bool firstMouse = true;

// timing
float deltaTime = 0.0f;
float lastFrame = glfwGetTime();
int timeMultiplier = 1;
int timeMultiplierIndex = 0;

// constants
constexpr float sscale = 1.0f; // scale of the Solar System (1:1)
const std::vector<std::string> faces           = {"right", "left", "top", "bottom", "front", "back"}; // cubemap faces
const std::vector<unsigned int> timewarpValues = {1, 2, 3, 5, 10, 25, 50, 100, 250, 500, 1000, 2500, 5000, 10000, 25000, 50000, 100000, 250000, 500000, 1000000, 2500000, 5000000, 10000000}; // timewarp values
const std::vector<unsigned int> numOfSteps     = {1, 1, 2, 2, 3,  3,  5,  5,   10,  10,  25,   25,   50,   50,    100,   100,   100,    100,    100,    100,     100,     100,     100};     // number of steps depending on time multiplier
constexpr unsigned int numOfPlanets            = 26;

std::vector<std::string> planetSFNames;

Date currentDate;

bool isServer;
int timestamp;

float pitch, yaw, roll;
glm::vec3 ndv;

float throttle = 0.0f;
bool enginesOn = false;
float fuelConsumption;   // liters/s
float fuel = 3000000.0f; // in liters

// image VBO and VAO
unsigned int imageVBO, imageVAO;

unsigned int tutorialSlide = 0;
const std::vector<std::vector<std::string>> tutorialTexts = {
    {"Welcome to the SSE3 tutorial. Here, you will learn the controls, and gameplay mechanics.", "Follow the tutorial instructions to advance the tutorial, and press space here to go to the next slide"},
    {"Firstly, take a look at everything. To do so, hold the right mouse button and drag it around", "(press space to go to next slide)"},
    {"Use WASDQE to control the rocket. WASD rotates the rocket around space, QE rotates the rocket around its axis"},
    {"Scroll with your mouse wheel to zoom in/out from the rocket", "(press space to go to next slide)"},
    {"Press T to toggle the engine"},
    {"Use R/F to manage throttle"},
    {"Tired of waiting for the rocket to move? Use <> keys to manage the time multiplier.", "Its value is shown on the top of the game window"},
    {"Press F1 to toggle a special menu. It shows the orbits of objects, helper texts, and more"},
    {"Now time for the interesting stuff. Click at the Moon to focus onto it", "The text above the rocket should change. (press space to go to next slide)"},
    {"The text above the rocket is the required transfer velocity", "In other words, it's the velocity you need to gain in order to", "get the appropriate transfer orbit. (press space to go to next slide)"},
    {"If you zoom in enough, you can see a white circle near your rocket", "You need to rotate the rocket so it points towards that circle", "(press space to go to next slide)"},
    {"Now thrust the rocket until the velocity text becomes around zero", "(press space to go to next slide)"},
    {"You now have the appropriate transfer orbit. If you don't want to wait like 4 days", "to get to the moon, you can use the time multiplier to speed things up.", "(press space to go to next slide)"},
    {"You can also go to other planets like this, just be sure to notice that you", "need to leave Earth's SOI before doing this.", "(press space to go to next slide)"},
    {"That's it for now. You can explore the vast Solar System, fly around", "(until you run out of fuel) and do whatever you want. You can", "also land on planets, but it's yet not perfect. (press space to go to next slide)"},
    {"You can continue playing in this tutorial, but your progress won't be saved.", "If you want your progress to be saved, go by the Start button in the main menu"}
};
const std::vector<std::vector<int>> tutAdvanceKeys = {{GLFW_KEY_SPACE}, {GLFW_KEY_SPACE}, {GLFW_KEY_W, GLFW_KEY_A, GLFW_KEY_S, GLFW_KEY_D, GLFW_KEY_Q, GLFW_KEY_E}, {GLFW_KEY_SPACE}, {GLFW_KEY_T}, {GLFW_KEY_R}, {GLFW_KEY_PERIOD}, {GLFW_KEY_F1}, {GLFW_KEY_SPACE}, {GLFW_KEY_SPACE}, {GLFW_KEY_SPACE}, {GLFW_KEY_SPACE}, {GLFW_KEY_SPACE}, {GLFW_KEY_SPACE}, {GLFW_KEY_SPACE}, {GLFW_KEY_SPACE}};

// structs
struct MouseInput
{
    double mouseX;
    double mouseY;

    bool lmbPressed = false;
    bool mmbPressed = false;
    bool rmbPressed = false;

    bool lmbPressedLastFrame = false;
    bool mmbPressedLastFrame = false;
    bool rmbPressedLastFrame = false;
};

MouseInput mouseInput;

struct PlanetKey 
{
    unsigned int xSegs, ySegs;
    
    bool operator<(const PlanetKey& other) const {
        if (xSegs != other.xSegs) return xSegs < other.xSegs;
        return ySegs < other.ySegs;
    }
};

struct PlanetData {
    unsigned int vao, vbo, ebo;
    unsigned int indexCount;

    std::vector<glm::vec3> positions;
    std::vector<glm::vec3> normals;
    std::vector<glm::vec2> texCoords;
};

struct SphereCollision 
{
    bool collisionState = false;
    unsigned int insideCounter;
    glm::dvec3 closestSurface;
};

static std::map<PlanetKey, PlanetData> planetCache;
static std::map<PlanetKey, PlanetData> cPlanetCache;
std::vector<std::vector<glm::vec3>> planetVertices(numOfPlanets);

bool orbitView = false;

unsigned int colorBuffer, depthBuffer;

unsigned int windowModeLastFrame = 0;
bool isWindowModeUpdated         = false;
bool isFullscreen                = false;

int transferBody = -1;

bool texturesLoaded = false;

int main(int argc, char* argv[]) {
    // glfw: initialize and configure
    // ------------------------------
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    bool windowOptionsFileDoesNotExist = false;

    // load window_options.json file
    // -----------------------------
    JSON window_options = loadJSON(std::filesystem::path(std::filesystem::path(getAppDataPath()) / "window_options.json").string().c_str(), false);

    if (window_options.error == -1)
        windowOptionsFileDoesNotExist = true;

    std::string windowModeS = "";
    if (!windowOptionsFileDoesNotExist)
    {
        windowModeS = getJSONValue(window_options, "windowMode");

        WIN_WIDTH  = (unsigned int)std::stoi(getJSONValue(window_options, "windowWidth"));
        WIN_HEIGHT = (unsigned int)std::stoi(getJSONValue(window_options, "windowHeight"));

        WIN_X = (unsigned int)std::stoi(getJSONValue(window_options, "windowX"));
        WIN_Y = (unsigned int)std::stoi(getJSONValue(window_options, "windowY"));
    }

    // glfw: get primary monitor resolution
    // ------------------------------------
    GLFWmonitor* primary = glfwGetPrimaryMonitor();
    const GLFWvidmode* mode = glfwGetVideoMode(primary);

    MONITOR_WIDTH  = (unsigned int)mode->width;
    MONITOR_HEIGHT = (unsigned int)mode->height;

    if (windowModeS == "fullscreen")
    {
        isFullscreen = true;

        SCR_WIDTH  = MONITOR_WIDTH;
        SCR_HEIGHT = MONITOR_HEIGHT;

        screenResolution = glm::uvec2(SCR_WIDTH, SCR_HEIGHT);
    }
    else if (windowModeS == "windowed")
    {
        SCR_WIDTH  = WIN_WIDTH;
        SCR_HEIGHT = WIN_HEIGHT;

        screenResolution = glm::uvec2(SCR_WIDTH, SCR_HEIGHT);
    }
    else
    {
        glfwGetMonitorWorkarea(primary, &WORK_AREA_X_POS, &WORK_AREA_Y_POS, &MAX_WIN_WIDTH, &MAX_WIN_HEIGHT);

        WIN_WIDTH  = MAX_WIN_WIDTH;
        WIN_HEIGHT = MAX_WIN_HEIGHT;

        WIN_X = WORK_AREA_X_POS;
        WIN_Y = WORK_AREA_Y_POS;

        SCR_WIDTH  = WIN_WIDTH  * 2;
        SCR_HEIGHT = WIN_HEIGHT * 2;

        screenResolution = glm::uvec2(SCR_WIDTH, SCR_HEIGHT);
    }

    // glfw window creation
    // --------------------
    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "Solar System Exploration 3", (isFullscreen ? primary : NULL), NULL);
    if (window == NULL)
    {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetMouseButtonCallback(window, (GLFWmousebuttonfun)mouse_click_callback);
    glfwSetScrollCallback(window, scroll_callback);
    glfwSetWindowPosCallback(window, (GLFWwindowposfun)window_pos_callback);

    // move window to saved coordinates if they exist
    // ----------------------------------------------
    if (!windowOptionsFileDoesNotExist)
        glfwSetWindowPos(window, WIN_X, WIN_Y);

    // glad: load all OpenGL function pointers
    // ---------------------------------------
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cout << "Failed to initialize GLAD" << std::endl;
        return -1;
    }

    genTextAtlas();

    // configure global opengl state
    // -----------------------------
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
    glPatchParameteri(GL_PATCH_VERTICES, 3);

    // build and compile shaders
    // -------------------------
    Shader shader(      getFilePath("Resources/shaders/pbr/pbr.vert").c_str(),                   getFilePath("Resources/shaders/pbr/pbr.frag").c_str(),                   getFilePath("Resources/shaders/pbr/pbr.tesc").c_str(),                   getFilePath("Resources/shaders/pbr/pbr.tese").c_str());
    Shader shaderTex(   getFilePath("Resources/shaders/pbr_textured/pbr_textured.vert").c_str(), getFilePath("Resources/shaders/pbr_textured/pbr_textured.frag").c_str(), getFilePath("Resources/shaders/pbr_textured/pbr_textured.tesc").c_str(), getFilePath("Resources/shaders/pbr_textured/pbr_textured.tese").c_str());
    Shader lightShader( getFilePath("Resources/shaders/light/light.vert").c_str(),               getFilePath("Resources/shaders/light/light.frag").c_str(),               getFilePath("Resources/shaders/light/light.geom").c_str());
    Shader skyboxShader(getFilePath("Resources/shaders/skybox/skybox.vert").c_str(),             getFilePath("Resources/shaders/skybox/skybox.frag").c_str(),             getFilePath("Resources/shaders/skybox/skybox.geom").c_str());
    Shader hdrShader(   getFilePath("Resources/shaders/hdr/hdr.vert").c_str(),                   getFilePath("Resources/shaders/hdr/hdr.frag").c_str(),                   getFilePath("Resources/shaders/hdr/hdr.geom").c_str());

    // build and compile 2D shaders
    // ----------------------------
    Shader textShader(    getFilePath("Resources/shaders/text/text.vert").c_str(),                   getFilePath("Resources/shaders/text/text.frag").c_str());
    Shader imageShader(   getFilePath("Resources/shaders/image/image.vert").c_str(),                 getFilePath("Resources/shaders/image/image.frag").c_str());
    Shader lineShader(    getFilePath("Resources/shaders/line/line.vert").c_str(),                   getFilePath("Resources/shaders/line/line.frag").c_str());
    Shader optDepthShader(getFilePath("Resources/shaders/optical-depth/optical-depth.vert").c_str(), getFilePath("Resources/shaders/optical-depth/optical-depth.frag").c_str());

    // load models
    // -----------
    Model rocketModel(getFilePath("Resources/resources/models/simple_rocket.obj"));
    Model cylinder(   getFilePath("Resources/resources/models/cylinder.obj"));
    Model cone(       getFilePath("Resources/resources/models/cone.obj"));
    Model saturnRings(getFilePath("Resources/resources/misc/rings/saturn_rings/saturn_rings.obj"));

    // setup cube vertices (for skybox)
    // --------------------------------
    float skyboxVertices[] = {
        // positions          
        -1.0f,  1.0f, -1.0f,
        -1.0f, -1.0f, -1.0f,
         1.0f, -1.0f, -1.0f,
         1.0f, -1.0f, -1.0f,
         1.0f,  1.0f, -1.0f,
        -1.0f,  1.0f, -1.0f,

        -1.0f, -1.0f,  1.0f,
        -1.0f, -1.0f, -1.0f,
        -1.0f,  1.0f, -1.0f,
        -1.0f,  1.0f, -1.0f,
        -1.0f,  1.0f,  1.0f,
        -1.0f, -1.0f,  1.0f,

         1.0f, -1.0f, -1.0f,
         1.0f, -1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,
         1.0f,  1.0f, -1.0f,
         1.0f, -1.0f, -1.0f,

        -1.0f, -1.0f,  1.0f,
        -1.0f,  1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,
         1.0f, -1.0f,  1.0f,
        -1.0f, -1.0f,  1.0f,

        -1.0f,  1.0f, -1.0f,
         1.0f,  1.0f, -1.0f,
         1.0f,  1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,
        -1.0f,  1.0f,  1.0f,
        -1.0f,  1.0f, -1.0f,

        -1.0f, -1.0f, -1.0f,
        -1.0f, -1.0f,  1.0f,
         1.0f, -1.0f, -1.0f,
         1.0f, -1.0f, -1.0f,
        -1.0f, -1.0f,  1.0f,
         1.0f, -1.0f,  1.0f
    };

    // skybox VAO and VBO
    unsigned int skyboxVAO, skyboxVBO;
    glGenVertexArrays(1, &skyboxVAO);
    glGenBuffers(1, &skyboxVBO);
    glBindVertexArray(skyboxVAO);
    glBindBuffer(GL_ARRAY_BUFFER, skyboxVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(skyboxVertices), &skyboxVertices, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);

    //std::cout << "Time elapsed to setup VBO/VAO: " << glfwGetTime() - start << std::endl;
    // generate depth map framebuffer
    /*unsigned int depthCubemapFBO;
    glGenFramebuffers(1, &depthCubemapFBO);

    const unsigned int SHADOW_WIDTH = 1024, SHADOW_HEIGHT = 1024;

    unsigned int depthCubemap;
    glGenTextures(1, &depthCubemap);
    glBindTexture(GL_TEXTURE_CUBE_MAP, depthCubemap);
    for (unsigned int i = 0; i < 6; ++i)
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_DEPTH_COMPONENT, SHADOW_WIDTH, SHADOW_HEIGHT, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);

    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

    glBindFramebuffer(GL_FRAMEBUFFER, depthCubemapFBO);
    glFramebufferTexture(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, depthCubemap, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);*/

    std::cout << screenResolution.x << "; " << screenResolution.y << std::endl;

    // initialize buffers
    // ------------------
    unsigned int fbo;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);

    glGenTextures(1, &colorBuffer);
    glBindTexture(GL_TEXTURE_2D, colorBuffer);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, SCR_WIDTH, SCR_HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glGenerateMipmap(GL_TEXTURE_2D);

    glGenTextures(1, &depthBuffer);
    glBindTexture(GL_TEXTURE_2D, depthBuffer);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, SCR_WIDTH, SCR_HEIGHT, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    // attach buffers
    // --------------
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorBuffer, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthBuffer, 0);

    //std::cout << "Time elapsed to setup framebuffer: " << glfwGetTime() - start << std::endl;

    // load PBR required textures
    // --------------------------
    unsigned int envCubemap     = loadCubemap(getFilePath("Resources/resources/textures/PBR"), "env_", faces, false, false);
    unsigned int irradianceMap  = loadCubemap(getFilePath("Resources/resources/textures/PBR"), "irradiance_", faces, false, true);
    unsigned int prefilterMap   = loadCubemap(getFilePath("Resources/resources/textures/PBR"), "prefilter_", faces, false, true);
    unsigned int brdfLUTTexture = loadTexture(getFilePath("Resources/resources/textures/PBR/brdf_lut.hdr").c_str(), false, true);

    //std::cout << "Time elapsed to load PBR textures: " << glfwGetTime() - start << std::endl;

    // configure environment cubemap
    // -----------------------------
    glBindTexture(GL_TEXTURE_CUBE_MAP, envCubemap);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    // optical depth texture
    // ---------------------
    unsigned int optDepthTex;
    glGenFramebuffers(1, &optDepthTex);
    glBindFramebuffer(GL_FRAMEBUFFER, optDepthTex);

    unsigned int optDepthColor;
    glGenTextures(1, &optDepthColor);
    glBindTexture(GL_TEXTURE_2D, optDepthColor);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, 4096, 4096, 0, GL_RED, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glBindFramebuffer(GL_FRAMEBUFFER, optDepthTex);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, optDepthColor, 0);

    std::vector<std::string> planetJSONPaths = {
        "Resources/resources/planets/sun.json",
        "Resources/resources/planets/mercury.json",
        "Resources/resources/planets/venus.json",
        "Resources/resources/planets/earth.json",
        "Resources/resources/planets/moon.json",
        "Resources/resources/planets/mars.json",
        "Resources/resources/planets/jupiter.json",
        "Resources/resources/planets/io.json",
        "Resources/resources/planets/europa.json",
        "Resources/resources/planets/ganymede.json",
        "Resources/resources/planets/callisto.json",
        "Resources/resources/planets/saturn.json",
        "Resources/resources/planets/uranus.json",
        "Resources/resources/planets/neptune.json",
        "Resources/resources/planets/mimas.json",
        "Resources/resources/planets/enceladus.json",
        "Resources/resources/planets/tethys.json",
        "Resources/resources/planets/dione.json",
        "Resources/resources/planets/rhea.json",
        "Resources/resources/planets/titan.json",
        "Resources/resources/planets/lapetus.json",
        "Resources/resources/planets/miranda.json",
        "Resources/resources/planets/ariel.json",
        "Resources/resources/planets/umbriel.json",
        "Resources/resources/planets/titania.json",
        "Resources/resources/planets/oberon.json",
    };

    std::unordered_map<std::string, Shader> shaderNames = {
        {"pbr", shader},
        {"pbr_textured", shaderTex},
        {"light", lightShader}
    };

    std::string missingTexturePath = "Resources/resources/textures/misc/missing_texture.jpeg";
    Image missingTexture = loadImage(getFilePath(missingTexturePath).c_str());
    std::vector<std::string> packOfMissingTextures = {missingTexturePath, missingTexturePath, missingTexturePath, missingTexturePath, missingTexturePath};

    std::vector<JSON> planetJSON;
    for (unsigned int i = 0; i < planetJSONPaths.size(); i++)
        planetJSON.push_back(loadJSON(planetJSONPaths[i].c_str()));

    std::vector<std::vector<std::string>> planetTexturePaths;
    for (unsigned int i = 0; i < planetJSONPaths.size(); i++)
    {
        if (!oneOfTexturesDoesntExist(parseTexturesJSON(planetJSONPaths[i].c_str())))
            planetTexturePaths.push_back(parseTexturesJSON(planetJSONPaths[i].c_str()));
        else
            planetTexturePaths.push_back(packOfMissingTextures);
    }

    std::vector<TextureSettings> planetTextureSettings;
    for (unsigned int i = 0; i < planetJSONPaths.size(); i++)
    {
        if (!oneOfTexturesDoesntExist(parseTexturesJSON(planetJSONPaths[i].c_str())))
            planetTextureSettings.push_back(parseTextureSettingsJSON(planetJSONPaths[i].c_str()));
        else
            planetTextureSettings.push_back(TextureSettings());
    }

    std::vector<Shader> planetShaders;
    for (unsigned int i = 0; i < planetJSONPaths.size(); i++)
        planetShaders.push_back(shaderNames.at(getJSONValue(planetJSON[i], "shader")));

    unsigned int numOfAtmospheres = 0;
    std::vector<unsigned int> planetsWithAtmospheres;

    std::vector<AtmosphereJSON> atmospheresSettings;
    for (unsigned int i = 0; i < planetJSONPaths.size(); i++)
    {
        atmospheresSettings.push_back(parseAtmosphereJSON(planetJSONPaths[i].c_str()));

        if (atmospheresSettings[i] != AtmosphereJSON())
        {
            numOfAtmospheres++;
            planetsWithAtmospheres.push_back(i);
        }
    }

    std::vector<std::vector<Texture>> textureLoad(planetTexturePaths.size(), std::vector<Texture>(planetTexturePaths[0].size(), Texture(0, 0, 0, 0)));
    std::vector<std::thread> texturesLoadingThreads;
    std::vector<std::vector<unsigned int>> loadedTextures(planetTexturePaths.size(), std::vector<unsigned int>(planetTexturePaths[0].size(), 0));

    // start multiple threads to load textures faster
    // ----------------------------------------------
    for (unsigned int i = 0; i < 14/*planetTexturePaths.size()*/; i++)
    {
        texturesLoadingThreads.emplace_back([i, &planetTexturePaths, &textureLoad]()
        {
            // find file names
            // ---------------
            std::vector<std::string> textureFileNames;
            for (unsigned int j = 0; j < planetTexturePaths[0].size(); j++)
            {
                if (planetTexturePaths[i][j] != "")
                {
                    std::string fileNameWithExtension = planetTexturePaths[i][j].substr(planetTexturePaths[i][j].find_last_of('/') + 1);
                    textureFileNames.push_back(fileNameWithExtension.erase(fileNameWithExtension.find_first_of('.')));
                }
                else
                {
                    textureFileNames.push_back("");
                }
            }

            // save texture cache to use later
            // -------------------------------
            for (unsigned int j = 0; j < planetTexturePaths[0].size(); j++)
                saveTextureCache(textureFileNames[j], planetTexturePaths[i][j]);

            // load cached textures
            // --------------------
            for (unsigned int j = 0; j < planetTexturePaths[0].size(); j++)
                textureLoad[i][j] = loadTextureCache(getFilePath("Resources/cache/TextureCache/") + textureFileNames[j] + ".tca");
        });
    }

    for (auto &t: texturesLoadingThreads)
        t.join();
    
    double t0 = glfwGetTime();
    std::cout << textureLoad.size() << std::endl;
    for (unsigned int i = 0; i < textureLoad.size(); i++)
    {
        for (unsigned int j = 0; j < textureLoad[0].size(); j++)
        {
            //std::cout << "generating texture " << i << ";" << j << std::endl;
            loadedTextures[i][j] = genTexture(textureLoad[i][j]);
            //textureLoad[i][j] = Texture();
        }
        //textureLoad[i] = {};
        std::cout << "finished i " << i << std::endl;
    }
    std::cout << "Loaded textures in " << (glfwGetTime() - t0) << " s\n";

    textureLoad.clear();
    texturesLoadingThreads.clear();
    
    // load cloud textures
    // -------------------
    std::vector<CloudsJSON> cloudsJSON;
    for (unsigned int i = 0; i < planetJSONPaths.size(); i++)
        cloudsJSON.push_back(parseCloudsJSON(planetJSONPaths[i].c_str()));

    std::vector<Texture> cloudsTextureLoad;
    std::vector<unsigned int> loadedCloudTextures;

    for (unsigned int i = 0; i < cloudsJSON.size(); i++)
    {
        saveTextureCache(cloudsJSON[i].textureName, cloudsJSON[i].texturePath);

        cloudsTextureLoad.push_back(loadTextureCache(getFilePath("Resources/cache/TextureCache/") + cloudsJSON[i].textureName + ".tca"));
        loadedCloudTextures.push_back(genTexture(cloudsTextureLoad[i]));
    }

    // Load UI textures
    // ----------------
    double t1 = glfwGetTime();
    Image objectNavImg   = loadImage(getFilePath("Resources/resources/textures/UI/objectnav.png").c_str());
    Image apoap_periapsi = loadImage(getFilePath("Resources/resources/textures/UI/apo-per.png").c_str());
    Image mmtl           = loadImage(getFilePath("Resources/resources/textures/UI/main_menu/mmtl_sse3.png").c_str());
    Image start_button   = loadImage(getFilePath("Resources/resources/textures/UI/main_menu/start.png").c_str());
    Image tut_button     = loadImage(getFilePath("Resources/resources/textures/UI/main_menu/tutorial.png").c_str());
    Image options_button = loadImage(getFilePath("Resources/resources/textures/UI/main_menu/options.png").c_str());
    Image quit_button    = loadImage(getFilePath("Resources/resources/textures/UI/main_menu/quit.png").c_str());
    Image start_hover    = loadImage(getFilePath("Resources/resources/textures/UI/main_menu/starth.png").c_str());
    Image tutorial_hover = loadImage(getFilePath("Resources/resources/textures/UI/main_menu/tutorialh.png").c_str());
    Image options_hover  = loadImage(getFilePath("Resources/resources/textures/UI/main_menu/optionsh.png").c_str());
    Image quit_hover     = loadImage(getFilePath("Resources/resources/textures/UI/main_menu/quith.png").c_str());
    Image options_panel  = loadImage(getFilePath("Resources/resources/textures/UI/main_menu/options_panel.png").c_str());
    Image options_close  = loadImage(getFilePath("Resources/resources/textures/UI/main_menu/options_close.png").c_str());
    Image black_overlap  = loadImage(getFilePath("Resources/resources/textures/UI/black_overlap.png").c_str());
    Image rtg_button     = loadImage(getFilePath("Resources/resources/textures/UI/esc_menu/rtg.png").c_str());
    Image rtg_hover      = loadImage(getFilePath("Resources/resources/textures/UI/esc_menu/rtgh.png").c_str());
    Image rtmm_button    = loadImage(getFilePath("Resources/resources/textures/UI/esc_menu/rtmm.png").c_str());
    Image rtmm_hover     = loadImage(getFilePath("Resources/resources/textures/UI/esc_menu/rtmmh.png").c_str());
    Image drdown_item_bg = loadImage(getFilePath("Resources/resources/textures/UI/main_menu/options/dropdown_item_bg.png").c_str());
    Image drdown_tri_dwn = loadImage(getFilePath("Resources/resources/textures/UI/main_menu/options/dropdown_triangle_down.png").c_str());
    Image drdown_tri_up  = loadImage(getFilePath("Resources/resources/textures/UI/main_menu/options/dropdown_triangle_up.png").c_str());

    Image game_bottom_panel = loadImage(getFilePath("Resources/resources/textures/UI/game/bottom_panel.png").c_str());
    Image engines_off       = loadImage(getFilePath("Resources/resources/textures/UI/game/engines_off.png").c_str());
    Image engines_on        = loadImage(getFilePath("Resources/resources/textures/UI/game/engines_on.png").c_str());

    Image timewarp_panel = loadImage(getFilePath("Resources/resources/textures/UI/game/timewarp_panel/panel.png").c_str());
    Image timewarp_left  = loadImage(getFilePath("Resources/resources/textures/UI/game/timewarp_panel/left.png").c_str());
    Image timewarp_right = loadImage(getFilePath("Resources/resources/textures/UI/game/timewarp_panel/right.png").c_str());

    Image throttle_arrow = loadImage(getFilePath("Resources/resources/textures/UI/game/throttle_arrow.png").c_str());
    std::cout << "Finished loading UI textures in " << (glfwGetTime() - t1) << " s\n";

    // configure irradiance map
    // ------------------------
    glBindTexture(GL_TEXTURE_CUBE_MAP, irradianceMap);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    // shader configuration
    // --------------------
    hdrShader.use();
    hdrShader.setInt("colorTex", 0);
    hdrShader.setInt("depthTex", 1);
    hdrShader.setInt("opticalDepthTex", 2);

    shader.use();
    shader.setInt("heightMap", 2);
    shader.setInt("irradianceMap", 3);
    shader.setInt("prefilterMap", 4);
    shader.setInt("brdfLUT", 5);

    shaderTex.use();
    shaderTex.setInt("albedoMap", 0);
    shaderTex.setInt("metallicMap", 1);
    shaderTex.setInt("roughnessMap", 2);
    shaderTex.setInt("irradianceMap", 3);
    shaderTex.setInt("prefilterMap", 4);
    shaderTex.setInt("brdfLUT", 5);
    shaderTex.setInt("heightMap", 6);
    shaderTex.setInt("normalMap", 7);

    imageShader.use();
    imageShader.setFloat("brightness", 1.0f);

    glm::vec3 lightColor = glm::vec3(400000000000000000000000.0f, 400000000000000000000000.0f, 400000000000000000000000.0f);

    glBindTexture(GL_TEXTURE_CUBE_MAP, envCubemap);
    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
    
    // configure prefilter map
    // -----------------------
    glBindTexture(GL_TEXTURE_CUBE_MAP, prefilterMap);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);

    // configure brdf-lut texture
    // --------------------------
    glBindTexture(GL_TEXTURE_2D, brdfLUTTexture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glm::dvec3 spawnPos;
    glm::dvec3 spawnVel;

    std::string rocketSaveFilePath = getAppDataPath() + "/world1/save.txt";
    PlayerSaveData playerSaveData;

    if (!std::filesystem::exists(rocketSaveFilePath))
    {
        spawnPos = parseCelestialJSONData("Resources/resources/planets/earth.json").position;
        spawnVel = parseCelestialJSONData("Resources/resources/planets/earth.json").velocity;
    }
    else
    {
        playerSaveData = readPlayerSaveFileBinary("save", "world1");

        spawnPos = playerSaveData.state.r;
        spawnVel = playerSaveData.state.v;

        fuel = playerSaveData.fuelLeft;
    }

    spawnPos /= glm::dvec3(1000.0);
    spawnVel /= glm::dvec3(1000.0);

    std::vector<std::string> bodyNames;
    for (unsigned int i = 0; i < planetJSON.size(); i++)
    {
        std::string name = getJSONValue(planetJSON[i], "name");

        bodyNames.push_back(name);
        planetSFNames.push_back((char)tolower(name[0]) + name.substr(1));
    }

    std::vector<CelestialBody> bodies;
    for (unsigned int i = 0; i < planetJSONPaths.size(); i++)
        bodies.push_back(parseCelestialJSONData(planetJSONPaths[i].c_str()));

    std::vector<float> planetRotations{0.0f};
    for (unsigned int i = 1; i < numOfPlanets; i++)
    {
        if (std::filesystem::exists(getAppDataPath() + "/world1/" + planetSFNames[i - 1] + ".txt"))
        {
            PlanetSaveData bodyData = readPlanetSaveFileBinary(planetSFNames[i - 1], "world1");

            bodies[i].position = bodyData.state.r;
            bodies[i].velocity = bodyData.state.v;

            planetRotations.push_back(bodyData.rotation);
        }
        else
        {
            planetRotations.push_back(0.0f);
        }
    }
    
    //bodies.push_back(CelestialBody(glm::dvec3(0.0), glm::dvec3(0.0), 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0)); // placeholder for player celestial data

    Rocket rocket(camera, 1000.0f, glm::dvec3(spawnPos.x - 100000.0, spawnPos.y, spawnPos.z), spawnVel, 0.00000000266972, glm::vec3(5.0f));
    bodies.push_back(rocket);

    if (!playerSaveData.isEmpty)
        rocket.rotationQuaternion = playerSaveData.rotationMatrix;

    bodyNames.push_back("Rocket");

    std::vector<bool> patchesOptions;

    for (unsigned int i = 0; i < planetJSON.size(); i++)
        patchesOptions.push_back(stob(getJSONValue(planetJSON[i], "patchedRendering")));

    std::vector<bool> collidable;
    for (unsigned int i = 0; i < planetJSON.size(); i++)
        collidable.push_back(stob(getJSONValue(planetJSON[i], "isCollidable")));

    std::vector<double> cloudHeights;
    for (unsigned int i = 0; i < cloudsJSON.size(); i++)
        cloudHeights.push_back(cloudsJSON[i].height);

    for (unsigned int i = 0; i < planetJSON.size(); i++)
    {
        std::string srs = getJSONValue(planetJSON[i], "soiRadius");
        if (!(srs == ""))
        {
            soiRadiuses.push_back(stod(srs) * 1000.0);
            planetRelativeBody.push_back(stoi(getJSONValue(planetJSON[i], "parentBody")));
        }
    }
    planetRelativeBody.push_back(0);

    // read trajectory colors
    // ----------------------
    std::vector<glm::vec3> trajectoryColors;
    for (unsigned int i = 1; i < planetJSON.size(); i++)
        trajectoryColors.push_back(glm::vec3(stof(getJSONValue(planetJSON[i], "trajectoryR")), stof(getJSONValue(planetJSON[i], "trajectoryG")), stof(getJSONValue(planetJSON[i], "trajectoryB"))));

    trajectoryColors.push_back(glm::vec3(1.0f));

    // get world state from file
    // -------------------------
    currentDate = readWorldStateBinary("world_state", "world1");

    // initialize UI engine
    // --------------------
    UIEngine uiEngine(screenResolution, window, {imageShader, textShader});

    // main menu scene
    // ---------------
    UIScene mainMenuScene(screenResolution);
    mainMenuScene.addImage(mmtl, glm::vec2(-0.278f, 0.27f), 0, glm::vec2(0.000520833333333f, 0.000925925925926f));                                                                                                                   // game title
    mainMenuScene.addHoverButton(start_button, start_hover,     glm::vec2(-0.34375f, -0.037f), [&]() {startCallback(bodies[numOfPlanets], playerSaveData);}, 0, imageShader, glm::vec2(0.000104166666667f, 0.000185185185185f));    // start button
    mainMenuScene.addHoverButton(tut_button, tutorial_hover,    glm::vec2(-0.34375f, -0.111f), [&]() {tutorialCallback(bodies[numOfPlanets], bodies[3]);},   0, imageShader, glm::vec2(0.000104166666667f, 0.000185185185185f));   // tutorial button
    mainMenuScene.addHoverButton(options_button, options_hover, glm::vec2(-0.34375f, -0.185f), optionsCallback,                                              0, imageShader, glm::vec2(0.000104166666667f, 0.000185185185185f));  // options button
    mainMenuScene.addHoverButton(quit_button, quit_hover,       glm::vec2(-0.34375f, -0.260f), [window]() {quitCallback(window);},                           0, imageShader, glm::vec2(0.000104166666667f, 0.000185185185185f)); // quit button

    // options scene
    // -------------
    UIScene optionsScene(screenResolution);
    optionsScene.addImage(options_panel, glm::vec2(0.0f), 0);
    optionsScene.addButton(Button(optionsCloseCallback, glm::vec2(850.0f, 450.0f), 0.2f, imageShader, options_close), 1);

    // game scene
    // ----------
    UIScene gameScene(screenResolution);
    gameScene.addImage(game_bottom_panel, glm::vec2(0.0f), 0, glm::vec2(0.000520833333333f, 0.000925925925926f));
    gameScene.addButton(Button([]() {enginesOn = !enginesOn;}, glm::vec2(0.109375f, -0.435185185185185f), glm::vec2(0.000520833333333f, 0.000925925925926f), imageShader, engines_off), 1);
    gameScene.addImage(timewarp_panel, glm::vec2(0.442708333333333f, 0.449074074074074f), 0, glm::vec2(0.000364583333333f, 0.000648148148148f));
    gameScene.addButton(Button([]() {if (timeMultiplierIndex != 0)                                    {timeMultiplierIndex -= 1;}}, glm::vec2(0.408854166666667f, 0.449074074074074f), glm::vec2(0.0003125f, 0.000555555555556f), imageShader, timewarp_left),  1);
    gameScene.addButton(Button([]() {if (timeMultiplier != timewarpValues[timewarpValues.size() - 1]) {timeMultiplierIndex += 1;}}, glm::vec2(0.4765625f,         0.449074074074074f), glm::vec2(0.0003125f, 0.000555555555556f), imageShader, timewarp_right), 1);
    //gameScene.addImage(throttle_arrow, glm::vec2(0.0f), 1);
    gameScene.addText(Text("", glm::vec2( 0.442708333333333f, 0.439814814814815f), glm::vec2(0.000260416666667f, 0.000462962962963f), glm::vec3(1.0f), textShader, true, true), 1);
    gameScene.addText(Text("", glm::vec2( 0.15625f,          -0.458333333333333f), glm::vec2(0.000520833333333f, 0.000925925925926f), glm::vec3(1.0f), textShader, true, true), 1);
    gameScene.addText(Text("", glm::vec2( 0.35f,             -0.458333333333333f), glm::vec2(0.000364583333333f, 0.000648148148148f), glm::vec3(1.0f), textShader, true, true), 1);
    gameScene.addText(Text("", glm::vec2(-0.475395833333333f, 0.486111111111111f), glm::vec2(0.00015625f,        0.000277777777778f), glm::vec3(1.0f), textShader, true, true), 0);

    // escape menu scene
    // -----------------
    UIScene escapeMenuScene(screenResolution);
    escapeMenuScene.addImage(black_overlap, glm::vec2(0.0f), 8);
    escapeMenuScene.addHoverButton(HoverButton(rtmmCallback, glm::vec2(0.0f, -0.046296296296296f), glm::vec2(0.00015625f, 0.000277777777778f), imageShader, rtmm_button, rtmm_hover), 9);
    escapeMenuScene.addHoverButton(HoverButton(rtgCallback,  glm::vec2(0.0f,  0.046296296296296f), glm::vec2(0.00015625f, 0.000277777777778f), imageShader, rtg_button,  rtg_hover),  9);

    // add scenes to engine
    // --------------------
    uiEngine.addScene(mainMenuScene);
    uiEngine.addScene(optionsScene);
    uiEngine.addScene(gameScene);
    uiEngine.addScene(escapeMenuScene);

    // initialize buttons
    // ------------------
    Button rtgESCButton  = Button(rtgCallback,  glm::vec2(SCR_WIDTH / 2, SCR_HEIGHT / 2 + 50.0f), 0.3f, imageShader, rtg_button);
    Button rtmmESCButton = Button(rtmmCallback, glm::vec2(SCR_WIDTH / 2, SCR_HEIGHT / 2 - 50.0f), 0.3f, imageShader, rtmm_button);

    ThreadPool planetRenderThreads(numOfPlanets);
    std::atomic<int> threadsLeft = 0;

    // render to optical depth texture
    // -------------------------------
    glBindFramebuffer(GL_FRAMEBUFFER, optDepthTex);
    glViewport(0, 0, 4096, 4096);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        optDepthShader.use();
        renderQuad();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    saveTexture(optDepthColor, getFilePath("Resources/resources/textures/HDR"), "optical_depth", 4096, 4096, GL_RED, GL_FLOAT, EXT_HDR);

    double lastSemiMajorAxis = 0.0;
    double lastEccentricity  = 0.0;
    double lastInclination   = 0.0;
    double lastTime          = 0.0;
    double lastDeltaVelocity = INFINITY;

    glm::dvec3 lastVelocityVector = glm::dvec3(0.0);
    glm::dvec3 lastRocketVelocity = glm::dvec3(0.0);

    bool lastDeltaVelocityShow = false;

    unsigned int boundBody = 0;

    Transfer transfer;
    glm::dvec3 transferWindow;

    OrbitalObject rocketOrbital;
    OrbitalObject moonOrbital;
    std::mutex orbitalElementsMutex;

    std::thread navigatorThread([&]() {
        while (!glfwWindowShouldClose(window))
        {
            if (!menuState.inMenu && orbitView && transferBody != -1)
            {
                {
                    std::lock_guard<std::mutex> lock_rom(orbitalElementsMutex);
                    rocketOrbital = findOrbitalElements(bodies[numOfPlanets].position - bodies[boundBody].position,                        bodies[numOfPlanets].velocity - bodies[boundBody].velocity,                        bodies[boundBody].mu);
                    moonOrbital   = findOrbitalElements(bodies[transferBody].position - bodies[planetRelativeBody[transferBody]].position, bodies[transferBody].velocity - bodies[planetRelativeBody[transferBody]].velocity, bodies[planetRelativeBody[transferBody]].mu);
                }

                //if ((((abs(rocketOrbital.orbit.semiMajorAxis - lastSemiMajorAxis) > 10000) || (abs(rocketOrbital.orbit.eccentricity - lastEccentricity) > 0.01) || (abs(rocketOrbital.orbit.inclination - lastInclination) > 0.1)) || (glfwGetTime() - lastTime) * timeMultiplier >= 10.0) && (rocketOrbital.orbit.semiMajorAxis * (1 - rocketOrbital.orbit.eccentricity) > bodies[3].averageRadius) && (pow(glm::length(rocketOrbital.state.v), 2) / 2.0 - bodies[3].mu / glm::length(rocketOrbital.state.r) < 0.0))
                //{
                    double minFlightTime = (planetRelativeBody[transferBody] == 0 ? 720.0  : 24.0);
                    double maxFlightTime = (planetRelativeBody[transferBody] == 0 ? 8760.0 : 96.0);

                    Transfer moonTransfer = findTransferWindow(0.0, 720.0, minFlightTime, maxFlightTime, 1.0, 1.0, rocketOrbital, moonOrbital, bodies[boundBody].mu);

                    if (/*(moonTransfer.departureTime <= 8760.0 * 3600.0)*/ /*&& (moonTransfer.deltaVelocity < lastDeltaVelocity)*/ /*&&*/ /*(abs(lastDeltaVelocity - moonTransfer.deltaVelocity) > 1000.0) &&*/ !(enginesOn && throttle > 0.0))
                    {
                        transfer = moonTransfer;
                        ObjectState rv;
                        rv.r = bodies[numOfPlanets].position;
                        rv.v = bodies[numOfPlanets].velocity;
                        transferWindow = rv.r;//findMeanPosition(0/*transfer.departureTime, rv, bodies[0].mu);
                        //std::cout << bodies[numOfPlanets].position << "; " << transferWindow << "; " << glm::length(bodies[numOfPlanets].position - transferWindow) << std::endl;
                        //std::cout << transferWindow << std::endl;
                        //std::cout << transfer.out.A << "; " << transfer.out.z << "; " << transfer.out.y << "; " << transfer.out.f << "; " << transfer.out.g << "; " << transfer.out.r1l << "; " << transfer.out.r2l << "; " << transfer.out.r1 << "; " << transfer.out.r2 << "; " << glm::length(transfer.out.r1) << "; " << glm::length(transfer.out.r2) << std::endl;

                        lastDeltaVelocity  = transfer.deltaVelocity;
                        lastVelocityVector = transfer.velocityVector;
                        lastRocketVelocity = bodies[numOfPlanets].velocity;
                    }

                    lastSemiMajorAxis = rocketOrbital.orbit.semiMajorAxis;
                    lastEccentricity  = rocketOrbital.orbit.eccentricity;
                    lastInclination   = rocketOrbital.orbit.inclination;
                    
                    lastTime = glfwGetTime();
                //}
                //else if ((glfwGetTime() - lastTime) * timeMultiplier >= 10.0)
                //{
                    //lastTime = glfwGetTime();
                //}
            }
        }
    });

    navigatorThread.detach();

    glm::dquat orbitalCameraQuaternion, localQuaternion;

    glm::dvec3 lastD = glm::dvec3(0.0);

    bool firstD = true;
    bool lastViewSwitch = false;

    double lastYaw, lastPitch = 0.0;

    bool idk = false;

    unsigned int menuBody = 3;
    glm::dvec3 menuCameraPosition = glm::dvec3(bodies[menuBody].position.x/sscale + 1000000.0f, bodies[menuBody].position.y/sscale + 1000000.0f, bodies[menuBody].position.z/sscale + 50000000.0f);    

    std::vector<std::string> DBT_m_o_wm = {"Windowed", "Fullscreen"};
    Dropdown D_m_o_wm(DBT_m_o_wm, imageShader, textShader, drdown_item_bg, drdown_item_bg, drdown_tri_dwn, drdown_tri_up, glm::vec2(1500.0f, 850.0f), 0.1f, 0.4f);

    if (windowModeS == "fullscreen")
        D_m_o_wm.selected = 1;

    float saveTimer = 0.0f;

    // vector that holds the angle of rotation around axis of every planet
    // -------------------------------------------------------------------
    std::vector<float> rotationsAroundAxis = planetRotations;
    std::mutex rotationsAroundAxisMutex;

    bool firstFrame = true;

    // fill the keys pressed last frame vector with default values (false)
    // -------------------------------------------------------------------
    defaultKPLFfill();

    // render loop
    // -----------
    while (!glfwWindowShouldClose(window))
    {
        timestamp += 1;

        // input
        // -----
        processInput(window);
        rocket.processControls(window, camera, gameState.inTutorial, tutorialSlide);

        // get cursor position
        // -------------------
        glfwGetCursorPos(window, &mouseInput.mouseX, &mouseInput.mouseY);

        // per-frame time logic
        // --------------------
        float currentFrame = static_cast<float>(glfwGetTime());
        deltaTime = currentFrame - lastFrame;
        if (timestamp == 1 && deltaTime > 0.1f)
            deltaTime = 0.1f;            
        lastFrame = currentFrame;

        float fps = 1.0f / deltaTime;

        timeMultiplier = timewarpValues[timeMultiplierIndex];

        rocket.update(deltaTime);

        for (unsigned int i = 0; i < numOfSteps[timeMultiplierIndex]; i++)
        {
            unsigned int j = 0;
            for (auto &body : bodies)
            {
                if (!menuState.inMenu && !menuState.escMenu)
                {
                    body.updateObject(bodies, deltaTime * timeMultiplier / numOfSteps[timeMultiplierIndex]);
                    
                    if (j == numOfPlanets)
                    {
                        rocket.position          = bodies[numOfPlanets].position;
                        rocket.velocity          = bodies[numOfPlanets].velocity;
                        rocket.totalAcceleration = bodies[numOfPlanets].totalAcceleration;
                    }
                }

                j++;
            }
        }

        float yaw   = camera.Yaw   / 57.296f;
        float pitch = camera.Pitch / 57.296f;

        float deltaYaw   = yaw   - lastYaw;
        float deltaPitch = pitch - lastPitch;

        // calculate thrust acceleration of the rocket and calculate total acceleration
        glm::dvec3 thrustAccel = glm::normalize(rocket.rotationQuaternion * glm::dvec3(0.0, 1.0, 0.0)) * 150.0;
        glm::dvec3 totalAccel  = bodies[numOfPlanets].totalAcceleration + thrustAccel;

        bodies[numOfPlanets].velocity += (enginesOn ? (double)(throttle/100) : 0) * (totalAccel * ((double)deltaTime * timeMultiplier));

        // check whatever body we are close to
        bool isViewSwitchHeight = false;
        unsigned int viewSwitchBody;
        double distance = INFINITY;
        for (unsigned int i = 0; i < numOfPlanets; i++)
        {
            if (glm::length(bodies[numOfPlanets].position - bodies[i].position) - bodies[i].averageRadius <= bodies[i].viewSwitchHeight)
            {
                isViewSwitchHeight = true;

                if (!lastViewSwitch)
                    firstD = true;

                lastViewSwitch = true;
            }
            else if (!lastViewSwitch)
            {
                lastViewSwitch = false;
            }

            if (glm::length(bodies[numOfPlanets].position - bodies[i].position) < distance)
            {
                distance       = glm::length(bodies[numOfPlanets].position - bodies[i].position);
                viewSwitchBody = i;
            }
        }

        glm::dvec3 d = glm::normalize(bodies[numOfPlanets].position - bodies[viewSwitchBody].position);

        if (firstD)
        {
            orbitalCameraQuaternion = glm::dquat(glm::dvec3(0.0, 1.0, 0.0), d);
            localQuaternion         = glm::dquat(1.0, 0.0, 0.0, 0.0);

            lastD = d;
            firstD = false;

        }
        else
        {
            localQuaternion = glm::angleAxis((double)-deltaYaw, glm::dvec3(0.0, 1.0, 0.0)) * localQuaternion * glm::angleAxis((double)-deltaPitch, glm::dvec3(1.0, 0.0, 0.0));
            orbitalCameraQuaternion = glm::normalize(glm::dquat(glm::dot(lastD, d) + 1.0, glm::cross(lastD, d)) * orbitalCameraQuaternion);

            lastD = d;
        }

        lastYaw   = yaw;
        lastPitch = pitch;

        glm::dvec3 orbitalCameraPosition = (isViewSwitchHeight ? (orbitalCameraQuaternion * localQuaternion) : localQuaternion) * glm::dvec3(0.0, 0.0, static_cast<double>(camera.Zoom));
        camera.OrbitalCameraPosition = orbitalCameraPosition / glm::dvec3(static_cast<double>(camera.Zoom));

        if (menuState.inMenu)
            camera.Position = menuCameraPosition;
        else
            camera.Position = glm::dvec3(bodies[numOfPlanets].position.x/sscale, bodies[numOfPlanets].position.y/sscale, bodies[numOfPlanets].position.z/sscale) - orbitalCameraPosition;

        // find which planet/moon's SOI is the rocket located in
        // -----------------------------------------------------
        for (unsigned int i = 0; i < numOfPlanets; i++)
            if (glm::length(bodies[numOfPlanets].position - bodies[i].position) < soiRadiuses[i])
                boundBody = i;

        planetRelativeBody[numOfPlanets] = boundBody;

        // initialize and simulate trajectories
        // ------------------------------------
        std::vector<TrajectorySimulator> trajectories(numOfPlanets);
        if (orbitView && !menuState.inMenu)
        {
            for (unsigned int i = 1; i < numOfPlanets; i++)
            {
                if (boundBody == planetRelativeBody[i])
                {
                    trajectories[i - 1] = TrajectorySimulator(bodies[i], bodies[planetRelativeBody[i]], planetRelativeBody[i]); // planet trajectories
                    trajectories[i - 1].simulateTrajectory();
                }
            }

            trajectories[numOfPlanets - 1] = TrajectorySimulator(bodies[numOfPlanets], bodies[boundBody], boundBody); // player trajectory
            trajectories[numOfPlanets - 1].simulateTrajectory();
        }

        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, SCR_WIDTH, SCR_HEIGHT);
            glEnable(GL_DEPTH_TEST);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            glm::mat4 projection = glm::perspective(glm::radians(45.0f), (float)SCR_WIDTH / (float)SCR_HEIGHT, 0.1f, 100000000000000000.0f); // 100 quintillion meters far plane (1e17, or 100 trillion (1e14) km)
            glm::mat4 orthoProjection = glm::ortho(0.0f, (float)SCR_WIDTH, 0.0f, (float)SCR_HEIGHT);
            glm::mat4 view;

            if (!menuState.inMenu)
                view = camera.GetViewMatrix(bodies[numOfPlanets].position, (isViewSwitchHeight ? (orbitalCameraQuaternion * localQuaternion) : localQuaternion) * glm::dvec3(0.0, 1.0, 0.0));
            else
                view = camera.GetViewMatrix(bodies[menuBody].position, (isViewSwitchHeight ? (orbitalCameraQuaternion * localQuaternion) : localQuaternion) * glm::dvec3(0.0, 1.0, 0.0));

            // setup shaders
            // -------------
            shader.use();
            shader.setMat4("projection", projection);
            shader.setMat4("view", view);

            lightShader.use();
            lightShader.setMat4("projection", projection);
            lightShader.setMat4("view", view);

            shaderTex.use();
            shaderTex.setMat4("projection", projection);
            shaderTex.setMat4("view", view);

            hdrShader.use();
            hdrShader.setMat4("projection", projection);
            hdrShader.setMat4("view", view);
            hdrShader.setMat4("invViewProj", glm::inverse(projection * view));

            shader.use();

            shader.setVec3("albedo", glm::vec3(1.0f, 0.0f, 0.0f));
            shader.setFloat("ao", 1.0f);
            shader.setVec3("camPos", glm::vec3(0.0f, 0.0f, 0.0f));
            for (unsigned int i = 0; i < 1; i++) {
                shader.setVec3("lightPositions[" + std::to_string(i) + "]", -camera.Position);
                shader.setVec3("lightColors[" + std::to_string(i) + "]", glm::vec3(lightColor[0], lightColor[1], lightColor[2]));
            }

            hdrShader.use();
            hdrShader.setVec3("camPos", glm::vec3(0.0f, 0.0f, 0.0f));
            hdrShader.setVec3("lightPos", -camera.Position);
            
            shaderTex.use();

            shaderTex.setVec3("camPos", glm::vec3(0.0f, 0.0f, 0.0f));
            for (unsigned int i = 0; i < 1; i++) {
                shaderTex.setVec3("lightPositions[" + std::to_string(i) + "]", -camera.Position);
                shaderTex.setVec3("lightColors[" + std::to_string(i) + "]", glm::vec3(lightColor[0], lightColor[1], lightColor[2]));
            }

            // bind PBR textures
            bindPBRTextures(irradianceMap, prefilterMap, brdfLUTTexture);

            glm::dmat4 model = glm::dmat4(1.0);

            std::vector<bool> renderState(numOfPlanets);
            std::mutex renderStateMutex;
            std::vector<glm::mat4> modelMatrices(numOfPlanets);
            std::mutex modelMatricesMutex;
            std::vector<glm::mat4> rotationMatrices(numOfPlanets);
            std::mutex rotationMatricesMutex;
            std::vector<unsigned int> numOfSegments(numOfPlanets);
            std::mutex numOfSegmentsMutex;
            std::vector<glm::dvec3> planetScales(numOfPlanets);
            std::mutex planetScalesMutex;
            std::vector<bool> collisionTestState(numOfPlanets);
            std::mutex collisionTestStateMutex;

            // looped planet initialization
            // ----------------------------
            for (unsigned int i = 0; i < numOfPlanets; i++)
            {
                if (i == numOfPlanets)
                    continue;

                threadsLeft++;
                planetRenderThreads.enqueue([&, i] {
                    float distanceToPlanet           = glm::length(static_cast<glm::vec3>(bodies[i].position - camera.Position));
                    float distanceFromPlayerToPlanet = glm::length(static_cast<glm::vec3>(bodies[i].position - bodies[numOfPlanets].position));

                    float apparentSize       = bodies[i].averageRadius / distanceToPlanet;
                    float apparentSizePlayer = bodies[i].averageRadius / distanceFromPlayerToPlanet;

                    if (apparentSize > 0.001 || i == 0)
                    {
                        {
                            std::lock_guard<std::mutex> lock_rsm(renderStateMutex);
                            renderState[i] = true;
                        }

                        glm::dmat4 planet_model(1.0);

                        glm::dvec3 planetScale = glm::dvec3(bodies[i].equatorialRadius, bodies[i].polarRadius, bodies[i].equatorialRadius);

                        if (i > 0)
                        {
                            float newRotationAroundAxis = glm::radians(bodies[i].rotationSpeed * timeMultiplier);

                            {
                                std::lock_guard<std::mutex> lock_rax(rotationsAroundAxisMutex);
                                rotationsAroundAxis[i] += newRotationAroundAxis * deltaTime;
                            }
                        }

                        setupPlanetModel(planet_model, bodies[i].position, planetScale, camera.Position, bodies[i].axialTilt, rotationsAroundAxis[i]);

                        {
                            std::lock_guard<std::mutex> lock_mmm(modelMatricesMutex);
                            modelMatrices[i] = planet_model;
                        }

                        glm::mat3 rotationMatrixY = glm::mat3(glm::vec3(glm::cos(rotationsAroundAxis[i]), 0.0f, glm::sin(rotationsAroundAxis[i])), glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(-glm::sin(rotationsAroundAxis[i]), 0.0f, glm::cos(rotationsAroundAxis[i])));                                              // rotation matrix for Y axis (rotation around axis)
                        glm::mat3 rotationMatrixZ = glm::mat3(glm::vec3(glm::cos(glm::radians(bodies[i].axialTilt)), -glm::sin(glm::radians(bodies[i].axialTilt)), 0.0f), glm::vec3(glm::sin(glm::radians(bodies[i].axialTilt)), glm::cos(glm::radians(bodies[i].axialTilt)), 0.0f), glm::vec3(0.0f, 0.0f, 1.0f));  // rotation matrix for Z axis (axial tilt)
                        glm::mat3 rotationMatrix = rotationMatrixY * rotationMatrixZ;

                        {
                            std::lock_guard<std::mutex> lock_rmm(rotationMatricesMutex);
                            rotationMatrices[i] = rotationMatrix;
                        }

                        unsigned int minSeg = 8;
                        unsigned int maxSeg = 256;

                        unsigned int k = 256;
                        unsigned int segments = (unsigned int)(k * apparentSize);

                        segments = std::clamp(segments, minSeg, maxSeg);

                        {
                            std::lock_guard<std::mutex> lock_nsm(numOfSegmentsMutex);
                            numOfSegments[i] = segments;
                        }

                        if (apparentSizePlayer > 0.1)
                        {
                            {
                                std::lock_guard<std::mutex> lock_ctm(collisionTestStateMutex);
                                collisionTestState[i] = true;
                            }

                            glm::dvec3 planetScale = glm::dvec3(bodies[i].equatorialRadius, bodies[i].polarRadius, bodies[i].equatorialRadius);

                            {
                                std::lock_guard<std::mutex> lock_psm(planetScalesMutex);
                                planetScales[i] = planetScale;
                            }
                        }
                        else
                        {
                            std::lock_guard<std::mutex> lock_ctm(collisionTestStateMutex);
                            collisionTestState[i] = false;
                        }
                    }
                    else
                    {
                        std::lock_guard<std::mutex> lock_rsm(renderStateMutex);
                        renderState[i] = false;
                    }

                    threadsLeft--;
                });
            }

            // wait for all threads to finish
            while (threadsLeft > 0)
                std::this_thread::yield();

            glm::dvec3 collisionPoint;
            unsigned int collisionBody;

            bool collisionAnywhere = false;

            // looped planet rendering
            // -----------------------
            for (unsigned int i = 0; i < numOfPlanets; i++)
            {
                if (!renderState[i])
                    continue;

                planetShaders[i].use();

                if (loadedTextures[i][0] != 0) bindDiffuseTexture(  loadedTextures[i][0]);
                if (loadedTextures[i][1] != 0) bindMetallicTexture( loadedTextures[i][1]);
                if (loadedTextures[i][2] != 0) bindRoughnessTexture(loadedTextures[i][2]);
                if (loadedTextures[i][3] != 0) bindHeightTexture(   loadedTextures[i][3]);
                if (loadedTextures[i][4] != 0) bindNormalTexture(   loadedTextures[i][4]);

                planetShaders[i].setBool("flipHor", planetTextureSettings[i].flipHorizontally);
                planetShaders[i].setBool("skipRM",  planetTextureSettings[i].skipRM);
                planetShaders[i].setMat4("model", static_cast<glm::mat4>(modelMatrices[i]));

                planetShaders[i].setMat3("rotationMatrix", rotationMatrices[i]);

                if (collidable[i] && collisionTestState[i] && !menuState.inMenu && !firstFrame)
                {
                    glm::uvec2 hitSegment = checkForCollision(bodies[numOfPlanets].position, bodies[boundBody].position, bodies[boundBody].equatorialRadius, numOfSegments[i]);
                    collisionBody = i;

                    glm::dvec3 collisionPosition = renderSphereCollision(patchesOptions[i], numOfSegments[i], numOfSegments[i], hitSegment, planetScales[i], glm::normalize(bodies[i].position - bodies[numOfPlanets].position), bodies[numOfPlanets].position - bodies[i].position, Texture(0, 0, 0, 0), i);//textureLoad[3][3]);
                    collisionPoint               = collisionPosition;

                    collisionAnywhere = true;
                }
                else
                {
                    renderSphere(patchesOptions[i], numOfSegments[i], numOfSegments[i]);
                }
            }

            if (!menuState.inMenu && !firstFrame && collisionAnywhere)
            {
                if (glm::length(bodies[numOfPlanets].position - bodies[collisionBody].position) <= (glm::length(collisionPoint) + 100.0))
                {
                    if (glm::dot(bodies[numOfPlanets].velocity - bodies[collisionBody].velocity, glm::normalize(bodies[collisionBody].position - bodies[numOfPlanets].position)) > 0.0)
                        bodies[numOfPlanets].velocity = bodies[collisionBody].velocity;

                    if (glm::length(bodies[numOfPlanets].position - bodies[collisionBody].position) < glm::length(collisionPoint))
                        bodies[numOfPlanets].position += (collisionPoint - (bodies[numOfPlanets].position - bodies[collisionBody].position));
                }
            }

            // collision
            // ---------
            if (!firstFrame && !menuState.inMenu && collisionAnywhere)
            {
                glm::dvec3 collisionPush = pushPlayerToSurface(bodies[numOfPlanets], bodies[collisionBody], planetVertices[collisionBody], numOfSegments[collisionBody], numOfSegments[collisionBody], bodies[collisionBody].equatorialRadius + 10.0);
                if (collisionPush != glm::dvec3(0.0))
                {
                    bodies[numOfPlanets].position += collisionPush;
                    camera.Position = glm::dvec3(bodies[numOfPlanets].position.x/sscale, bodies[numOfPlanets].position.y/sscale, bodies[numOfPlanets].position.z/sscale) - orbitalCameraPosition;
                    
                    // reset player's velocity
                    glm::dvec3 relativeVelocity = bodies[numOfPlanets].velocity - bodies[collisionBody].velocity;
                    bodies[numOfPlanets].velocity = (relativeVelocity - max(0.0, glm::dot(relativeVelocity, glm::normalize(bodies[collisionBody].position - bodies[numOfPlanets].position))) * glm::normalize(bodies[collisionBody].position - bodies[numOfPlanets].position)) + bodies[collisionBody].velocity;
                }
            }

            // render skybox
            // set depth function to GL_LEQUAL so fragment passes if it is less or equal to previous value
            glDepthFunc(GL_LEQUAL);
            // setup matrices and other values
            skyboxShader.use();
            skyboxShader.setInt("environmentMap", 0);
            skyboxShader.setMat4("view", view);
            skyboxShader.setMat4("projection", projection);
            skyboxShader.setFloat("exposure", 0.1f);

            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_CUBE_MAP, envCubemap);
                
            glBindVertexArray(skyboxVAO);
            glDrawArrays(GL_TRIANGLES, 0, 36);

            // set depth func to GL_LESS back
            glDepthFunc(GL_LESS);

            shaderTex.use();

            model = glm::dmat4(1.0);
            
            shader.use();

            glActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, 0);

            // render rocket model
            // -------------------
            model = glm::dmat4(1.0);
            model = glm::translate(model, bodies[numOfPlanets].position - camera.Position);
            model = glm::scale(model, glm::dvec3(1.0));
            glm::dmat4 casted_quat = glm::mat4_cast(rocket.rotationQuaternion);

            if (!glm::approximately_equal_to(casted_quat, glm::mat4(0.0f)))
                model *= glm::mat4_cast(rocket.rotationQuaternion);

            shader.setMat4("model", model);
            shader.setVec3("albedo", glm::vec3(1.0f));
            rocketModel.DrawPatched(shader);

            // render Saturn rings
            // -------------------
            glEnable(GL_BLEND);
            model = glm::dmat4(1.0);
            model = glm::translate(model, bodies[11].position - camera.Position);
            model = glm::scale(model, glm::dvec3(1000000.0));
            model = glm::rotate(model, glm::radians(26.7), glm::dvec3(0.0, 0.0, 1.0));

            shaderTex.use();
            shaderTex.setMat4("model", model);
            saturnRings.DrawPatched(shaderTex);
            glDisable(GL_BLEND);

            // render trajectories
            // -------------------
            glEnable(GL_DEPTH_TEST);
            glDepthMask(GL_TRUE);
            
            lineShader.use();
            lineShader.setMat4("projection", orthoProjection);

            // render trajectories
            // -------------------
            if (orbitView && !menuState.inMenu)
                for (unsigned int i = 0; i < trajectories.size(); i++)
                    trajectories[i].renderTrajectory(camera, view, projection, SCR_WIDTH, SCR_HEIGHT, trajectoryColors[i], lineShader);

            // render velocity arrows
            // ----------------------
            glm::dvec3 relativeVelocity = bodies[numOfPlanets].velocity - bodies[boundBody].velocity;
        
            double velocityScale = glm::length(relativeVelocity) / 200.0;

            glm::dvec3 towardsPlanet   = glm::normalize(bodies[viewSwitchBody].position - bodies[numOfPlanets].position);
            glm::dvec3 rightFromPlanet = glm::cross(glm::dvec3(0.0, 1.0, 0.0), -towardsPlanet);
            glm::dvec3 forward         = glm::cross(-towardsPlanet, rightFromPlanet);

            glm::dvec3 awayFromPlanet  = -towardsPlanet;
            glm::dvec3 leftFromPlanet  = -rightFromPlanet;
            glm::dvec3 backward        = -forward;

            double velocityTowardsPlanet = round(glm::dot(relativeVelocity, towardsPlanet)   * 10.0) / 10.0;
            double velocityRight         = round(glm::dot(relativeVelocity, rightFromPlanet) * 10.0) / 10.0;
            double velocityForward       = round(glm::dot(relativeVelocity, forward)         * 10.0) / 10.0;

            double velocityAwayFromPlanet = round(glm::dot(relativeVelocity, awayFromPlanet) * 10.0) / 10.0;
            double velocityLeftFromPlanet = round(glm::dot(relativeVelocity, leftFromPlanet) * 10.0) / 10.0;
            double velocityBackward       = round(glm::dot(relativeVelocity, backward)       * 10.0) / 10.0;

            if (!menuState.inMenu && orbitView && camera.Zoom <= 1000.0f)
            {
                if (!isViewSwitchHeight)
                    renderArrow(bodies[numOfPlanets].position, (float)velocityScale, (glm::vec3)glm::normalize(-relativeVelocity), 5.0f, cylinder, cone, lightShader, camera);

                if (isViewSwitchHeight)
                {
                    if (velocityTowardsPlanet > 0.0)
                        renderArrow(bodies[numOfPlanets].position, (float)velocityTowardsPlanet  / 100.0f, (glm::vec3)-towardsPlanet,   5.0f, cylinder, cone, lightShader, camera);
                    else if (velocityAwayFromPlanet > 0.0)
                        renderArrow(bodies[numOfPlanets].position, (float)velocityAwayFromPlanet / 100.0f, (glm::vec3)-awayFromPlanet,  5.0f, cylinder, cone, lightShader, camera);
                    
                    if (velocityRight > 0.0)
                        renderArrow(bodies[numOfPlanets].position, (float)velocityRight          / 100.0f, (glm::vec3)-rightFromPlanet, 5.0f, cylinder, cone, lightShader, camera);
                    else if (velocityLeftFromPlanet > 0.0)
                        renderArrow(bodies[numOfPlanets].position, (float)velocityLeftFromPlanet / 100.0f, (glm::vec3)-awayFromPlanet,  5.0f, cylinder, cone, lightShader, camera);

                    if (velocityForward > 0.0)
                        renderArrow(bodies[numOfPlanets].position, (float)velocityForward  / 100.0f, (glm::vec3)-forward,  5.0f, cylinder, cone, lightShader, camera);
                    else if (velocityBackward > 0.0)
                        renderArrow(bodies[numOfPlanets].position, (float)velocityBackward / 100.0f, (glm::vec3)-backward, 5.0f, cylinder, cone, lightShader, camera);
                }
            }

        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        hdrShader.use();
        hdrShader.setInt("numOfPlanets", numOfAtmospheres);

        for (unsigned int i = 0; i < numOfAtmospheres; i++)
        {
            hdrShader.setVec3("planetWorldPos[" + std::to_string(i) + "]", bodies[planetsWithAtmospheres[i]].position - camera.Position);
            hdrShader.setVec3("wavelengths["    + std::to_string(i) + "]", atmospheresSettings[planetsWithAtmospheres[i]].wavelengths);

            hdrShader.setFloat("planetRadius["     + std::to_string(i) + "]", bodies[planetsWithAtmospheres[i]].polarRadius/sscale);
            hdrShader.setFloat("atmosphereHeight[" + std::to_string(i) + "]", (float)atmospheresSettings[planetsWithAtmospheres[i]].height);

            hdrShader.setFloat("densityFalloff["     + std::to_string(i) + "]", atmospheresSettings[planetsWithAtmospheres[i]].densityFalloff);
            hdrShader.setFloat("scatteringStrength[" + std::to_string(i) + "]", atmospheresSettings[planetsWithAtmospheres[i]].scatteringStrength);
        }

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, colorBuffer);
        glGenerateMipmap(GL_TEXTURE_2D);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, depthBuffer);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, optDepthColor);

        renderQuad();

        glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);

        // copy depth from fbo to default framebuffer
        // ------------------------------------------
        glBlitFramebuffer(0, 0, SCR_WIDTH, SCR_HEIGHT, 0, 0, SCR_WIDTH, SCR_HEIGHT, GL_DEPTH_BUFFER_BIT, GL_NEAREST);

        // enable blending
        // ---------------
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        // render Earth clouds
        // -------------------
        model = glm::dmat4(1.0);
        shaderTex.use();

        bindDiffuseTexture(loadedCloudTextures[3]);
        bindMetallicTexture(0);
        bindRoughnessTexture(0);
        bindHeightTexture(0);
        bindNormalTexture(loadedTextures[3][4]);

        setupPlanetModel(model, bodies[3].position, glm::dvec3(bodies[3].averageRadius + cloudHeights[3]), camera.Position, bodies[3].axialTilt, rotationsAroundAxis[3] * 2.0f);

        glm::mat3 rotationMatrixY = glm::mat3(glm::vec3(glm::cos(rotationsAroundAxis[3] * 2.0f), 0.0f, glm::sin(rotationsAroundAxis[3] * 2.0f)), glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(-glm::sin(rotationsAroundAxis[3] * 2.0f), 0.0f, glm::cos(rotationsAroundAxis[3] * 2.0f)));                  // rotation matrix for Y axis (rotation around axis)
        glm::mat3 rotationMatrixZ = glm::mat3(glm::vec3(glm::cos(glm::radians(bodies[3].axialTilt)), -glm::sin(glm::radians(bodies[3].axialTilt)), 0.0f), glm::vec3(glm::sin(glm::radians(bodies[3].axialTilt)), glm::cos(glm::radians(bodies[3].axialTilt)), 0.0f), glm::vec3(0.0f, 0.0f, 1.0f));  // rotation matrix for Z axis (axial tilt)
        glm::mat3 rotationMatrix  = rotationMatrixY * rotationMatrixZ;

        shaderTex.setMat4("model", static_cast<glm::mat4>(model));
        shaderTex.setMat3("rotationMatrix", rotationMatrix);
                
        renderSphere(true, 128, 128);

        // calculate fuel consumption and update fuel left
        // -----------------------------------------------
        fuelConsumption = throttle/100 * 12890.0f;
        if (enginesOn)
        {
            fuel -= fuelConsumption * deltaTime;
            if (fuel <= 0.0f)
            {
                fuel = 0.0f;
                enginesOn = false; 
                throttle = 0.0f;
            }
        }

        glDisable(GL_DEPTH_TEST);

        // render pointers to bodies
        // -------------------------
        if (!menuState.inMenu && orbitView)
        {
            std::vector<glm::vec2> bpPositions(bodyNames.size());
            for (unsigned int i = 0; i < bodyNames.size(); i++)
            {
                if (glm::dot(glm::normalize(bodies[i].position - (glm::dvec3)camera.Position), (glm::dvec3)camera.Right) > 0.0) // check if the target is in front of the camera
                {
                    glm::vec2 bodyScreenPos = convert3Dto2D(bodies[i].position - camera.Position, view, projection, SCR_WIDTH, SCR_HEIGHT);
                    bodyScreenPos -= glm::dvec2(SCR_WIDTH, SCR_HEIGHT) / 2.0;
                    bodyScreenPos /= glm::dvec2(SCR_WIDTH, SCR_HEIGHT);

                    bpPositions[i] = bodyScreenPos;

                    // skip if too close to parent body to avoid overlapping
                    // -----------------------------------------------------
                    if (planetRelativeBody[i] != 0)
                        if (glm::length(bodyScreenPos - bpPositions[planetRelativeBody[i]]) < 10.0f)
                            continue;

                    Button bp([i]() {setTransferBody(transferBody, i);}, bodyScreenPos, glm::vec2(0.000078125f, 0.000138888888889f), imageShader, objectNavImg);
                    bp.Render(glm::vec2(mouseInput.mouseX - SCR_WIDTH / 2.0, -(mouseInput.mouseY - SCR_HEIGHT / 2.0)), mouseInput.lmbPressed, mouseInput.lmbPressedLastFrame, SCR_WIDTH, SCR_HEIGHT, true);

                    RenderText(textShader, bodyNames[i], glm::vec2(bodyScreenPos.x, bodyScreenPos.y + 35.0f), glm::vec2(0.4f)/*glm::vec2(0.000208333333333f, 0.00037037037037f)*/, glm::vec3(1.0f), true, true, glm::uvec2(SCR_WIDTH, SCR_HEIGHT));
                }
            }
        }

        // render text
        // -----------
        std::string fps_s      = "FPS: " + std::to_string(fps);
        std::string throttle_s = "Throttle: " + std::format("{:.1f}", throttle) + "%";
        std::string fuel_s     = "Fuel: " + std::format("{:.1f}", fuel / 3e6 * 100.0f) + "%"; // divide the left fuel by original fuel and multiply by 100 to get in percents
        std::string tm_s       = "Time multiplier: " + std::to_string(timeMultiplier);

        textShader.use();
        textShader.setMat4("projection", orthoProjection); // switch to orthographic projection for rendering text
        imageShader.use();
        imageShader.setMat4("projection", orthoProjection);
        imageShader.setFloat("transparency", 1.0f);
        if (!menuState.inMenu)
        {
            //RenderText(textShader, fps_s, glm::vec2(5.0f, SCR_HEIGHT - 15.0f), 0.3f, glm::vec3(1.0f), false);
            /*RenderText(textShader, throttle_s, SCR_WIDTH/4, 10.0f, 0.5f, glm::vec3(1.0f), true);
            RenderText(textShader, fuel_s, 3*SCR_WIDTH/4, 10.0f, 0.5f, glm::vec3(1.0f), true);
            RenderText(textShader, tm_s, SCR_WIDTH / 2, SCR_HEIGHT - 15.0f, 0.3f, glm::vec3(1.0f), true);
            RenderText(textShader, currentDate.date, 3*SCR_WIDTH/4, SCR_HEIGHT - 15.0f, 0.3f, glm::vec3(1.0f), true);*/
        }

        if (menuState.options)
        {
            //RenderText(textShader, "Window mode", glm::vec2(SCR_WIDTH / 6.4f, SCR_HEIGHT / 1.27f), SCR_HEIGHT / 2160.0f, glm::vec3(1.0f), true);

            /*D_m_o_wm.position     = glm::vec2(SCR_WIDTH / 1.28f, SCR_HEIGHT / 1.27f);
            D_m_o_wm.button_scale = SCR_HEIGHT / 10800.0f;
            D_m_o_wm.text_scale   = SCR_HEIGHT / 2700.0f;

            D_m_o_wm.render(glm::vec2(mouseInput.mouseX - SCR_WIDTH / 2, -(mouseInput.mouseY - SCR_HEIGHT / 2)), mouseInput.lmbPressed, mouseInput.lmbPressedLastFrame, SCR_WIDTH, SCR_HEIGHT);*/
        }

        // render apoapsis and periapsis and also transfer window
        // ------------------------------------------------------
        if (!menuState.inMenu && orbitView)
        {
            if (camera.Zoom <= 10000000000.0f)
            {
                if (glm::length(trajectories[numOfPlanets - 1].apoapsis) > 0.0)
                {
                    glm::vec2 a = glm::vec2(convert3Dto2D(trajectories[numOfPlanets - 1].apoapsis + bodies[boundBody].position - camera.Position,  view, projection, SCR_WIDTH, SCR_HEIGHT).x, convert3Dto2D(trajectories[numOfPlanets - 1].apoapsis + bodies[boundBody].position - camera.Position,  view, projection, SCR_WIDTH, SCR_HEIGHT).y);
                    std::string apoapsiss  = std::to_string(std::round((trajectories[numOfPlanets - 1].apoapsisd  - bodies[boundBody].averageRadius)  / 100.0)  / 10.0).substr(0, std::to_string(std::round(trajectories[numOfPlanets - 1].apoapsisd   / 100.0)  / 10.0).find(".") + 2);

                    //RenderCenteredImage(imageShader, apoap_periapsi, a.x, a.y, 0.05f);
                    //RenderText(textShader, apoapsiss  + " km", glm::vec2(a.x, a.y + 50.0f), 0.4f, glm::vec3(1.0f), true);
                }

                glm::vec2 p = glm::vec2(convert3Dto2D(trajectories[numOfPlanets - 1].periapsis + bodies[boundBody].position - camera.Position, view, projection, SCR_WIDTH, SCR_HEIGHT).x, convert3Dto2D(trajectories[numOfPlanets - 1].periapsis + bodies[boundBody].position - camera.Position, view, projection, SCR_WIDTH, SCR_HEIGHT).y);
                std::string periapsiss = std::to_string(std::round((trajectories[numOfPlanets - 1].periapsisd - bodies[boundBody].averageRadius)  / 100.0)  / 10.0).substr(0, std::to_string(std::round(trajectories[numOfPlanets - 1].periapsisd  / 100.0)  / 10.0).find(".") + 2);
                
                //RenderCenteredImage(imageShader, apoap_periapsi, p.x, p.y, 0.05f);
                //RenderText(textShader, periapsiss + " km", glm::vec2(p.x, p.y + 50.0f), 0.4f, glm::vec3(1.0f), true);

                glm::vec2 bp = glm::vec2(convert3Dto2D((bodies[numOfPlanets].position + transfer.burnDirection * 5.0) - camera.Position, view, projection, SCR_WIDTH, SCR_HEIGHT));
                //RenderCenteredImage(imageShader, apoap_periapsi, bp.x, bp.y, 0.05f); // burn direсtion point
            }

            if (transferBody != -1)
            {
                if (false)//glm::length(bodies[numOfPlanets].position - (transferWindow + bodies[0].position)) > 20000000.0)
                {
                    glm::vec2 tw = glm::vec2(convert3Dto2D((transferWindow) - camera.Position, view, projection, SCR_WIDTH, SCR_HEIGHT));
                    //RenderCenteredImage(imageShader, apoap_periapsi, tw.x, tw.y, 0.05f);
                    //RenderText(textShader, "Transfer window", glm::vec2(tw.x, tw.y + 75.0f), 0.4f, glm::vec3(1.0f));
                }
                else
                {
                    if (enginesOn && throttle > 0.0)
                        transferWindow = bodies[numOfPlanets].position;

                    if (!lastDeltaVelocityShow)
                    {
                        lastRocketVelocity    = bodies[numOfPlanets].velocity;
                        lastDeltaVelocityShow = true;
                    }

                    if (!idk && glm::length(transfer.velocityVector) > 5000.0)
                        OrbitalObject newRocketOrbital = findOrbitalElements(bodies[numOfPlanets].position, bodies[numOfPlanets].velocity, bodies[0].mu);

                    if (transfer.velocityVector != glm::dvec3(0.0))
                        idk = true;

                    glm::vec2 tw = glm::vec2(convert3Dto2D(bodies[numOfPlanets].position - camera.Position, view, projection, SCR_WIDTH, SCR_HEIGHT));
                    //RenderText(textShader, std::to_string(glm::length(lastRocketVelocity + lastVelocityVector - bodies[numOfPlanets].velocity) / 1000.0) + " km/s", glm::vec2(tw.x, tw.y + 75.0f), 0.4f, glm::vec3(1.0f));
                }
            }

            // render velocities relative to planet
            // ------------------------------------
            if (isViewSwitchHeight && camera.Zoom <= 1000.0f)
            {
                glm::dvec3 relativeVelocity = bodies[numOfPlanets].velocity - bodies[viewSwitchBody].velocity;

                glm::vec2 vtpp = convert3Dto2D((bodies[numOfPlanets].position + towardsPlanet   * (5.0 + velocityTowardsPlanet / 50.0)) - camera.Position, view, projection, SCR_WIDTH, SCR_HEIGHT);
                glm::vec2 rfpp = convert3Dto2D((bodies[numOfPlanets].position + rightFromPlanet * (5.0 + velocityRight         / 50.0)) - camera.Position, view, projection, SCR_WIDTH, SCR_HEIGHT);
                glm::vec2 ffpp = convert3Dto2D((bodies[numOfPlanets].position + forward         * (5.0 + velocityForward       / 50.0)) - camera.Position, view, projection, SCR_WIDTH, SCR_HEIGHT);

                glm::vec2 vapp = convert3Dto2D((bodies[numOfPlanets].position + awayFromPlanet * (5.0 + velocityAwayFromPlanet / 50.0)) - camera.Position, view, projection, SCR_WIDTH, SCR_HEIGHT);
                glm::vec2 lfpp = convert3Dto2D((bodies[numOfPlanets].position + leftFromPlanet * (5.0 + velocityLeftFromPlanet / 50.0)) - camera.Position, view, projection, SCR_WIDTH, SCR_HEIGHT);
                glm::vec2 bfpp = convert3Dto2D((bodies[numOfPlanets].position + backward       * (5.0 + velocityBackward       / 50.0)) - camera.Position, view, projection, SCR_WIDTH, SCR_HEIGHT);

                std::string svtp = std::format("{:.1f}", velocityTowardsPlanet) + " m/s";
                std::string srfp = std::format("{:.1f}", velocityRight)         + " m/s";
                std::string sffp = std::format("{:.1f}", velocityForward)       + " m/s";

                std::string svap = std::format("{:.1f}", velocityAwayFromPlanet) + " m/s";
                std::string slfp = std::format("{:.1f}", velocityLeftFromPlanet) + " m/s";
                std::string sbfp = std::format("{:.1f}", velocityBackward)       + " m/s";

                /*if (velocityTowardsPlanet > 0.0)
                    //RenderText(textShader, svtp, glm::vec2(vtpp.x, vtpp.y), 0.4f, glm::vec3(1.0f));
                else if (velocityAwayFromPlanet > 0.0)
                    //RenderText(textShader, svap, glm::vec2(vapp.x, vapp.y), 0.4f, glm::vec3(1.0f));

                if (velocityRight > 0.0)
                    //RenderText(textShader, srfp, glm::vec2(rfpp.x, rfpp.y), 0.4f, glm::vec3(1.0f));
                else if (velocityLeftFromPlanet > 0.0)
                    //RenderText(textShader, slfp, glm::vec2(lfpp.x, lfpp.y), 0.4f, glm::vec3(1.0f));

                if (velocityForward > 0.0)
                    //RenderText(textShader, sffp, glm::vec2(ffpp.x, ffpp.y), 0.4f, glm::vec3(1.0f));
                else if (velocityBackward > 0.0)
                    //RenderText(textShader, sbfp, glm::vec2(bfpp.x, bfpp.y), 0.4f, glm::vec3(1.0f));*/
            }

            // render velocity text
            // --------------------
            if (!isViewSwitchHeight && camera.Zoom <= 1000.0f)
            {
                glm::vec2 vtp = convert3Dto2D((glm::normalize(bodies[numOfPlanets].velocity - bodies[boundBody].velocity) * (2 * velocityScale + 7.5) + bodies[numOfPlanets].position) - camera.Position, view, projection, SCR_WIDTH, SCR_HEIGHT);
                //RenderText(textShader, std::to_string(mouseInput.mouseX - SCR_WIDTH / 2.0) + ", " + std::to_string(-(mouseInput.mouseY - SCR_HEIGHT / 2.0))/*std::format("{:.4f}", glm::length(bodies[numOfPlanets].velocity - bodies[boundBody].velocity) / 1000.0) + " km/s"*/, glm::vec2(vtp.x, vtp.y), 0.4f, glm::vec3(1.0f));
            }
        }

        //glm::vec2 ecp = glm::vec2(convert3Dto2D((bodies[3].position + collisionPoint) - camera.Position, view, projection, SCR_WIDTH, SCR_HEIGHT));
        //RenderCenteredImage(imageShader, apoap_periapsi, ecp.x, ecp.y, 0.05f);

        uiEngine.scenes[2].buttons[1][0].image = enginesOn ? engines_on : engines_off;
        uiEngine.scenes[2].texts[1][0].text    = std::to_string(timeMultiplier);
        uiEngine.scenes[2].texts[1][1].text    = std::format("{:.1f}", round(throttle * 10.0f) / 10.0f) + "%";
        uiEngine.scenes[2].texts[1][2].text    = fuel_s + " (" + std::format("{:.0f}", fuel) + " liters)";
        uiEngine.scenes[2].texts[0][0].text    = fps_s;

        // render UI
        // ---------
        uiEngine.update({menuState.inMenu && !menuState.options, menuState.options, !menuState.inMenu, menuState.escMenu}, true);

        // tutorial text
        // -------------
        /*if (!menuState.inMenu && gameState.inTutorial)
        {
            for (unsigned int i = 0; i < tutorialTexts[tutorialSlide].size(); i++)
                //RenderText(textShader, tutorialTexts[tutorialSlide][i], glm::vec2(SCR_WIDTH / 2.0f, SCR_HEIGHT / 2.0f + SCR_HEIGHT / 3.0f - i * (SCR_HEIGHT / 25.0f)), 0.5f, glm::vec3(1.0f), true);
        }*/

        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);

        mouseInput.lmbPressedLastFrame = mouseInput.lmbPressed;
        mouseInput.mmbPressedLastFrame = mouseInput.mmbPressed;
        mouseInput.rmbPressedLastFrame = mouseInput.rmbPressed;

        // glfw: swap buffers and poll IO events (keys pressed/released, mouse moved etc.)
        // -------------------------------------------------------------------------------
        glfwSwapBuffers(window);
        glfwPollEvents();

        isWindowModeUpdated = D_m_o_wm.selected != windowModeLastFrame;
        if (isWindowModeUpdated)
        {
            isFullscreen = D_m_o_wm.selected == 1;
            glfwSetWindowMonitor(window, (isFullscreen ? primary : NULL), WIN_X, WIN_Y, (isFullscreen ? mode->width : WIN_WIDTH), (isFullscreen ? mode->height : WIN_HEIGHT), GLFW_DONT_CARE);

            std::string windowOptionsContents = "{\n\t\"windowMode\": \"" + std::string(isFullscreen ? "fullscreen" : "windowed") + "\",\n\n\t\"windowWidth\": " + std::to_string(WIN_WIDTH) + ",\n\t\"windowHeight\": " + std::to_string(WIN_HEIGHT) + ",\n\n\t\"windowX\": " + std::to_string(WIN_X) + ",\n\t\"windowY\": " + std::to_string(WIN_Y) + "\n}";
            createSaveFile("window_options", "", windowOptionsContents, ".json");
        }
        windowModeLastFrame = D_m_o_wm.selected;

        if (!menuState.inMenu && ((abs(saveTimer - 5.0f) < 0.01f) || (saveTimer > 5.0f) || glfwWindowShouldClose(window)) && !gameState.inTutorial)
        {
            // create planet states
            // --------------------
            std::vector<PlanetSaveData> planetStates;
            for (unsigned int i = 1; i < numOfPlanets; i++)
                planetStates.push_back(PlanetSaveData(ObjectState(bodies[i].position, bodies[i].velocity), rotationsAroundAxis[i]));

            // save planet states in binary
            // ----------------------------
            for (unsigned int i = 0; i < planetStates.size(); i++)
                createSaveFileBinary(planetSFNames[i], "world1", planetStates[i]);
            
            // save player data
            // ----------------
            createSaveFileBinary("save", "world1", PlayerSaveData(ObjectState(bodies[numOfPlanets].position, bodies[numOfPlanets].velocity), fuel, glm::mat4_cast(rocket.rotationQuaternion)));

            // save world state (time, etc.)
            // -----------------------------
            createSaveFileBinary("world_state", "world1", currentDate);

            // reset save timer
            // ----------------
            saveTimer = 0.0f;
        }

        saveTimer += deltaTime;

        if (!menuState.inMenu)
            currentDate.increment(deltaTime * timeMultiplier);

        firstFrame = false;
    }

    // de-allocate all resources once they've outlived their purpose
    // -------------------------------------------------------------
    glDeleteVertexArrays(1, &skyboxVAO);
    glDeleteBuffers(1, &skyboxVBO);

    glDeleteFramebuffers(1, &fbo);
    glDeleteFramebuffers(1, &optDepthTex);

    glfwTerminate();
    return 0;
}

// process all input: query GLFW whether relevant keys are pressed/released this frame and react accordingly
// ---------------------------------------------------------------------------------------------------------
void processInput(GLFWwindow *window)
{
    // close window if escape key is pressed, or open escape menu if in-game
    // ---------------------------------------------------------------------
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
    {
        if (menuState.inMenu)
        {
            if (!menuState.options)
            {
                if (!keysPressedLastFrame[findIndexOfItem(keys, GLFW_KEY_ESCAPE)])
                    glfwSetWindowShouldClose(window, true);
            }
            else
            {
                menuState.options = false;
            }
        }
        else
        {
            if (!keysPressedLastFrame[findIndexOfItem(keys, GLFW_KEY_ESCAPE)])
                menuState.escMenu = !menuState.escMenu;
        }
    }

    // tutorial slide advance logic
    // ----------------------------
    if (gameState.inTutorial)
    {
        for (unsigned int i = 0; i < tutAdvanceKeys[tutorialSlide].size(); i++)
        {
            if (!(tutorialSlide == tutAdvanceKeys.size() - 1))
            {
                if (glfwGetKey(window, tutAdvanceKeys[tutorialSlide][i]) == GLFW_PRESS)
                    if (!keysPressedLastFrame[findIndexOfItem(keys, GLFW_KEY_SPACE)])
                        tutorialSlide++;
            }
            else
            {
                // end tutorial
                // ------------
                if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS)
                    if (!keysPressedLastFrame[findIndexOfItem(keys, GLFW_KEY_SPACE)])
                        gameState.inTutorial = false;
            }
        }
    }

    // rocket controls
    // ---------------
    if (!gameState.inTutorial)
    {
        if (glfwGetKey(window, GLFW_KEY_T) == GLFW_PRESS)
            if (!keysPressedLastFrame[findIndexOfItem(keys, GLFW_KEY_T)])
                enginesOn = !enginesOn;

        if (glfwGetKey(window, GLFW_KEY_R) == GLFW_PRESS && throttle != 100.0f)
        {
            throttle += 50.0f * deltaTime;
            if (throttle > 100.0f)
                throttle = 100.0f;
        }
        if (glfwGetKey(window, GLFW_KEY_F) == GLFW_PRESS && throttle != 0.0f)
        {
            throttle -= 50.0f * deltaTime;
            if (throttle < 0.0f)
                throttle = 0.0f;
        }
    }
    else
    {
        if (glfwGetKey(window, GLFW_KEY_T) == GLFW_PRESS && tutorialSlide >= 4)
            if (!keysPressedLastFrame[findIndexOfItem(keys, GLFW_KEY_T)])
                enginesOn = !enginesOn;

        if (glfwGetKey(window, GLFW_KEY_R) == GLFW_PRESS && throttle != 100.0f && tutorialSlide >= 5)
        {
            throttle += 50.0f * deltaTime;
            if (throttle > 100.0f)
                throttle = 100.0f;
        }
        if (glfwGetKey(window, GLFW_KEY_F) == GLFW_PRESS && throttle != 0.0f && tutorialSlide >= 5)
        {
            throttle -= 50.0f * deltaTime;
            if (throttle < 0.0f)
                throttle = 0.0f;
        }
    }

    // time control (speed up and slow down)
    // -------------------------------------
    if (!gameState.inTutorial)
    {
        if (glfwGetKey(window, GLFW_KEY_PERIOD) == GLFW_PRESS)
            if (!keysPressedLastFrame[findIndexOfItem(keys, GLFW_KEY_PERIOD)] && timeMultiplier != timewarpValues[timewarpValues.size() - 1])
                timeMultiplierIndex += 1;

        if (glfwGetKey(window, GLFW_KEY_COMMA) == GLFW_PRESS)
            if (!keysPressedLastFrame[findIndexOfItem(keys, GLFW_KEY_COMMA)] && timeMultiplierIndex != 0)
                timeMultiplierIndex -= 1;
    }
    else
    {
        if (glfwGetKey(window, GLFW_KEY_PERIOD) == GLFW_PRESS && tutorialSlide >= 6)
            if (!keysPressedLastFrame[findIndexOfItem(keys, GLFW_KEY_PERIOD)] && timeMultiplier != timewarpValues[timewarpValues.size() - 1])
                timeMultiplierIndex += 1;

        if (glfwGetKey(window, GLFW_KEY_COMMA) == GLFW_PRESS && tutorialSlide >= 6)
            if (!keysPressedLastFrame[findIndexOfItem(keys, GLFW_KEY_COMMA)] && timeMultiplierIndex != 0)
                timeMultiplierIndex -= 1;
    }

    if (!gameState.inTutorial)
    {
        if (glfwGetKey(window, GLFW_KEY_F1) == GLFW_PRESS)
            if (!keysPressedLastFrame[findIndexOfItem(keys, GLFW_KEY_F1)])
                orbitView = !orbitView;
    }
    else
    {
        if (glfwGetKey(window, GLFW_KEY_F1) == GLFW_PRESS && tutorialSlide >= 8)
            if (!keysPressedLastFrame[findIndexOfItem(keys, GLFW_KEY_F1)])
                orbitView = !orbitView;
    }

    updateKeysPressedLastFrame(window);
}

// regenerate buffers that use screen resolution after window resize
// -----------------------------------------------------------------
void regenerate_buffers(unsigned int &colorBuffer, unsigned int &depthBuffer)
{
    glBindTexture(GL_TEXTURE_2D, colorBuffer);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, SCR_WIDTH, SCR_HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL);

    glBindTexture(GL_TEXTURE_2D, depthBuffer);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, SCR_WIDTH, SCR_HEIGHT, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
}

// glfw: whenever the window size changed (by OS or user resize) this callback function executes
// ---------------------------------------------------------------------------------------------
void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
    glViewport(0, 0, width, height);

    SCR_WIDTH  = width;
    SCR_HEIGHT = height;

    screenResolution = glm::uvec2(SCR_WIDTH, SCR_HEIGHT);

    if (!(width == MONITOR_WIDTH && height == MONITOR_HEIGHT))
    {
        WIN_WIDTH  = width;
        WIN_HEIGHT = height;
    }

    createSaveFile("window_options", "", "{\n\t\"windowMode\": \"" + std::string("windowed") + "\",\n\n\t\"windowWidth\": " + std::to_string(WIN_WIDTH) + ",\n\t\"windowHeight\": " + std::to_string(WIN_HEIGHT) + ",\n\n\t\"windowX\": " + std::to_string(WIN_X) + ",\n\t\"windowY\": " + std::to_string(WIN_Y) + "\n}", ".json");
    regenerate_buffers(colorBuffer, depthBuffer);
}

// glfw: whenever the window position is changed, this callback is called
// ----------------------------------------------------------------------
void window_pos_callback(GLFWwindow* window, int xpos, int ypos)
{
    WIN_X = xpos;
    WIN_Y = ypos;

    createSaveFile("window_options", "", "{\n\t\"windowMode\": \"" + std::string("windowed") + "\",\n\n\t\"windowWidth\": " + std::to_string(WIN_WIDTH) + ",\n\t\"windowHeight\": " + std::to_string(WIN_HEIGHT) + ",\n\n\t\"windowX\": " + std::to_string(WIN_X) + ",\n\t\"windowY\": " + std::to_string(WIN_Y) + "\n}", ".json");
}

// glfw: whenever the mouse moves, this callback is called
// -------------------------------------------------------
void mouse_callback(GLFWwindow* window, double xposIn, double yposIn)
{
    if (!menuState.inMenu && !menuState.escMenu)
    {
        float xpos = static_cast<float>(xposIn);
        float ypos = static_cast<float>(yposIn);
        if (firstMouse)
        {
            lastX = xpos;
            lastY = ypos;
            firstMouse = false;
        }

        float xoffset = xpos - lastX;
        float yoffset = lastY - ypos; // reversed since y-coordinates go from bottom to top

        lastX = xpos;
        lastY = ypos;

        if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_TRUE)
            camera.ProcessMouseMovement(xoffset, yoffset);
    }
}

// glfw: whenever the mouse click is detected, this callback is called
// -------------------------------------------------------------------
void mouse_click_callback(GLFWwindow* window, int button, int action)
{
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS)
        mouseInput.lmbPressed = true;
    else if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_RELEASE)
        mouseInput.lmbPressed = false;
}

// glfw: whenever the mouse scroll wheel scrolls, this callback is called
// ----------------------------------------------------------------------
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset)
{
    camera.ProcessMouseScroll(static_cast<float>(yoffset));
}

unsigned int genTexture(Texture texture, bool gamma_correction, bool sixteenFloat)
{
    if (texture == Texture(0, 0, 0, 0))
        return 0;

    unsigned int textureID;
    glGenTextures(1, &textureID);
    if (texture.data)
    {
        GLenum format;
        if (gamma_correction) {
            if (texture.nrComponents == 3)
                format = GL_SRGB;
            else if (texture.nrComponents == 4)
                format = GL_SRGB_ALPHA;
        } else {
            if (texture.nrComponents == 1)
                format = GL_RED;
            else if (texture.nrComponents == 3)
                format = GL_RGB;
            else if (texture.nrComponents == 4)
                format = GL_RGBA;
        }

        glBindTexture(GL_TEXTURE_2D, textureID);
        if (gamma_correction) {
            if (format == GL_SRGB_ALPHA)
                glTexImage2D(GL_TEXTURE_2D, 0, format, texture.width, texture.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, texture.data);
            else
                glTexImage2D(GL_TEXTURE_2D, 0, format, texture.width, texture.height, 0, sixteenFloat ? GL_RGB16F : GL_RGB, sixteenFloat ? GL_FLOAT : GL_UNSIGNED_BYTE, texture.data);
        } else {
            glTexImage2D(GL_TEXTURE_2D, 0, format, texture.width, texture.height, 0, format, GL_UNSIGNED_BYTE, texture.data);
        }
        glGenerateMipmap(GL_TEXTURE_2D);

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        stbi_image_free(texture.data);
    }
    else
    {
        stbi_image_free(texture.data);
    }

    return textureID;
}

Image loadImage(char const * path, bool gamma_correction)
{
    unsigned int textureID;
    glGenTextures(1, &textureID);

    int width, height, nrComponents;
    unsigned char *data = stbi_load(path, &width, &height, &nrComponents, 0);
    if (data)
    {
        GLenum format;
        if (gamma_correction) {
            if (nrComponents == 3)
                format = GL_SRGB;
            else if (nrComponents == 4)
                format = GL_SRGB_ALPHA;
        } else {
            if (nrComponents == 1)
                format = GL_RED;
            else if (nrComponents == 3)
                format = GL_RGB;
            else if (nrComponents == 4)
                format = GL_RGBA;
        }

        glBindTexture(GL_TEXTURE_2D, textureID);
        if (gamma_correction) {
            if (format == GL_SRGB_ALPHA)
                glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
            else
                glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, data);
        } else {
            glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
        }
        glGenerateMipmap(GL_TEXTURE_2D);

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        //stbi_image_free(data);
    }
    else
    {
        std::cout << "Texture failed to load at path: " << path << std::endl;
        stbi_image_free(data);
    }

    Image image;
    image.ImageID = textureID;
    image.Size.x = width;
    image.Size.y = height;

    return image;
}

// loads a cubemap texture from 6 individual texture faces
// order:
// +X (right)
// -X (left)
// +Y (top)
// -Y (bottom)
// +Z (front) 
// -Z (back)
// -------------------------------------------------------
unsigned int loadCubemap(std::string path, std::string filename_start_text, vector<std::string> faces, bool gamma_correction, bool sixteenFloat)
{
    unsigned int textureID;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_CUBE_MAP, textureID);

    int width, height, nrChannels;
    for (unsigned int i = 0; i < faces.size(); i++)
    {
        unsigned char *data = stbi_load(getFilePath(path + "/" + filename_start_text + faces[i] + ".hdr").c_str(), &width, &height, &nrChannels, 0);
        if (data)
        {
            if (gamma_correction) {
                if (nrChannels == 4) {
                    glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_SRGB_ALPHA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
                } else if (nrChannels == 3) {
                    glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_SRGB, width, height, 0, sixteenFloat ? GL_RGB16F : GL_RGB, sixteenFloat ? GL_FLOAT : GL_UNSIGNED_BYTE, data);
                }
            } else {
                if (nrChannels == 4) {
                    glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
                } else if (nrChannels == 3) {
                    glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_RGB, width, height, 0, sixteenFloat ? GL_RGB16F : GL_RGB, sixteenFloat ? GL_FLOAT : GL_UNSIGNED_BYTE, data);
                }
            }
            stbi_image_free(data);
        }
        else
        {
            std::cout << "Cubemap texture failed to load at path: " << faces[i] << std::endl;
            stbi_image_free(data);
        }
    }
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

    return textureID;
}

static unsigned int quadVAO = 0;
void renderQuad() {
    static float quadVertices[] = {
      // positions           tex coords
        -1.0f, -1.0f, 0.0f,  0.0f, 0.0f,
        -1.0f,  1.0f, 0.0f,  0.0f, 1.0f,
         1.0f, -1.0f, 0.0f,  1.0f, 0.0f,
         1.0f,  1.0f, 0.0f,  1.0f, 1.0f
    };

    if (quadVAO == 0)
    {
        glGenVertexArrays(1, &quadVAO);

        unsigned int quadVBO;
        glGenBuffers(1, &quadVBO);

        glBindVertexArray(quadVAO);
        glBindBuffer(GL_ARRAY_BUFFER, quadVBO);

        glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), quadVertices, GL_STATIC_DRAW);

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
    }
    
    glBindVertexArray(quadVAO);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glBindVertexArray(0);
}

void renderSphere(bool patches, unsigned int X_SEGMENTS, unsigned int Y_SEGMENTS)
{
    PlanetKey key = {X_SEGMENTS, Y_SEGMENTS};
    if (planetCache.find(key) == planetCache.end())
    {
        PlanetData sphere;
        glGenVertexArrays(1, &sphere.vao);
        glGenBuffers(1, &sphere.vbo);
        glGenBuffers(1, &sphere.ebo);

        std::vector<glm::vec3> positions;
        std::vector<glm::vec2> uv;
        std::vector<glm::vec3> normals;
        std::vector<unsigned int> indices;

        const float PI = 3.14159265359f;
        for (unsigned int x = 0; x <= X_SEGMENTS; ++x)
        {
            for (unsigned int y = 0; y <= Y_SEGMENTS; ++y)
            {
                float xSegment = (float)x / (float)X_SEGMENTS;
                float ySegment = (float)y / (float)Y_SEGMENTS;
                float xPos = std::cos(xSegment * 2.0f * PI) * std::sin(ySegment * PI);
                float yPos = std::cos(ySegment * PI);
                float zPos = std::sin(xSegment * 2.0f * PI) * std::sin(ySegment * PI);

                glm::vec3 pos = glm::vec3(xPos, yPos, zPos);
                positions.push_back(pos);
                uv.push_back(glm::vec2(xSegment, ySegment));
                normals.push_back(pos);
            }
        }

        indices.clear();
        for (unsigned int y = 0; y < Y_SEGMENTS; ++y)
        {
            for (unsigned int x = 0; x < X_SEGMENTS; ++x)
            {
                indices.push_back(y       * (X_SEGMENTS + 1) + x);
                indices.push_back((y + 1) * (X_SEGMENTS + 1) + x);
                indices.push_back(y       * (X_SEGMENTS + 1) + x + 1);

                indices.push_back(y       * (X_SEGMENTS + 1) + x + 1);
                indices.push_back((y + 1) * (X_SEGMENTS + 1) + x);
                indices.push_back((y + 1) * (X_SEGMENTS + 1) + x + 1);
            }
        }
        sphere.indexCount = (unsigned int)indices.size();

        std::vector<float> data;
        for (unsigned int i = 0; i < positions.size(); ++i)
        {
            data.push_back(positions[i].x);
            data.push_back(positions[i].y);
            data.push_back(positions[i].z);           
            if (normals.size() > 0)
            {
                data.push_back(normals[i].x);
                data.push_back(normals[i].y);
                data.push_back(normals[i].z);
            }
            if (uv.size() > 0)
            {
                data.push_back(uv[i].x);
                data.push_back(uv[i].y);
            }
        }

        positions.clear();
        normals.clear();
        uv.clear();

        glBindVertexArray(sphere.vao);
        glBindBuffer(GL_ARRAY_BUFFER, sphere.vbo);
        glBufferData(GL_ARRAY_BUFFER, data.size() * sizeof(float), &data[0], GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sphere.ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), &indices[0], GL_STATIC_DRAW);
        unsigned int stride = (3 + 2 + 3) * sizeof(float);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
        glEnableVertexAttribArray(1);        
		glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(2);
		glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));

        planetCache[key] = sphere;
        data.clear();
    }

    PlanetData& sphere = planetCache[key];
    glBindVertexArray(sphere.vao);
    if (!patches)
        glDrawElements(GL_TRIANGLES, sphere.indexCount, GL_UNSIGNED_INT, 0);
    else
        glDrawElements(GL_PATCHES, sphere.indexCount, GL_UNSIGNED_INT, 0);
}

glm::dvec3 renderSphereCollision(bool patches, unsigned int X_SEGMENTS, unsigned int Y_SEGMENTS, glm::uvec2 hitSegment, glm::dvec3 scale, glm::dvec3 rayDirection, glm::dvec3 rayOrigin, Texture heightTexture, unsigned int planetIndex)
{
    PlanetKey key = {X_SEGMENTS, Y_SEGMENTS};
    bool collisionState = false;
    unsigned int insideCounter = 0;

    if (cPlanetCache.find(key) == cPlanetCache.end())
    {
        PlanetData sphere;
        glGenVertexArrays(1, &sphere.vao);
        glGenBuffers(1, &sphere.vbo);
        glGenBuffers(1, &sphere.ebo);

        std::vector<glm::vec2> uv;
        std::vector<unsigned int> indices;

        const float PI = 3.14159265359f;
        for (unsigned int x = 0; x <= X_SEGMENTS; ++x)
        {
            for (unsigned int y = 0; y <= Y_SEGMENTS; ++y)
            {
                float xSegment = (float)x / (float)X_SEGMENTS;
                float ySegment = (float)y / (float)Y_SEGMENTS;
                float xPos = std::cos(xSegment * 2.0f * PI) * std::sin(ySegment * PI);
                float yPos = std::cos(ySegment * PI);
                float zPos = std::sin(xSegment * 2.0f * PI) * std::sin(ySegment * PI);

                glm::vec3 pos = glm::vec3(xPos, yPos, zPos);
                sphere.positions.push_back(pos);
                uv.push_back(glm::vec2(xSegment, ySegment));
                sphere.texCoords.push_back(glm::vec2(xSegment, ySegment));
                sphere.normals.push_back(pos);
            }
        }

        indices.clear();
        for (unsigned int y = 0; y < Y_SEGMENTS; ++y)
        {
            for (unsigned int x = 0; x < X_SEGMENTS; ++x)
            {
                indices.push_back(y       * (X_SEGMENTS + 1) + x);
                indices.push_back((y + 1) * (X_SEGMENTS + 1) + x);
                indices.push_back(y       * (X_SEGMENTS + 1) + x + 1);

                indices.push_back(y       * (X_SEGMENTS + 1) + x + 1);
                indices.push_back((y + 1) * (X_SEGMENTS + 1) + x);
                indices.push_back((y + 1) * (X_SEGMENTS + 1) + x + 1);
            }
        }
        sphere.indexCount = (unsigned int)indices.size();

        std::vector<float> data;
        for (unsigned int i = 0; i < sphere.positions.size(); ++i)
        {
            data.push_back(sphere.positions[i].x);
            data.push_back(sphere.positions[i].y);
            data.push_back(sphere.positions[i].z);           
            if (sphere.normals.size() > 0)
            {
                data.push_back(sphere.normals[i].x);
                data.push_back(sphere.normals[i].y);
                data.push_back(sphere.normals[i].z);
            }
            if (uv.size() > 0)
            {
                data.push_back(uv[i].x);
                data.push_back(uv[i].y);
            }
        }

        glBindVertexArray(sphere.vao);
        glBindBuffer(GL_ARRAY_BUFFER, sphere.vbo);
        glBufferData(GL_ARRAY_BUFFER, data.size() * sizeof(float), &data[0], GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sphere.ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), &indices[0], GL_STATIC_DRAW);
        unsigned int stride = (3 + 2 + 3) * sizeof(float);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
        glEnableVertexAttribArray(1);        
		glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(2);
		glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));

        cPlanetCache[key] = sphere;
        data.clear();
    }

    PlanetData& sphere = cPlanetCache[key];
    glBindVertexArray(sphere.vao);
    if (!patches)
        glDrawElements(GL_TRIANGLES, sphere.indexCount, GL_UNSIGNED_INT, 0);
    else
        glDrawElements(GL_PATCHES, sphere.indexCount, GL_UNSIGNED_INT, 0);

    glm::dvec3 v0 = (glm::dvec3)sphere.positions[hitSegment.x * (X_SEGMENTS + 1) + hitSegment.y]                          * scale;
    glm::dvec3 v1 = (glm::dvec3)sphere.positions[hitSegment.x * (X_SEGMENTS + 1) + hitSegment.y + 1]                      * scale;
    glm::dvec3 v2 = (glm::dvec3)sphere.positions[((hitSegment.x + 1) % X_SEGMENTS) * (X_SEGMENTS + 1) + hitSegment.y]     * scale;
    glm::dvec3 v3 = (glm::dvec3)sphere.positions[((hitSegment.x + 1) % X_SEGMENTS) * (X_SEGMENTS + 1) + hitSegment.y + 1] * scale;

    v0.x = -v0.x;
    v0.z = -v0.z;

    v1.x = -v1.x;
    v1.z = -v1.z;

    v2.x = -v2.x;
    v2.z = -v2.z;

    v3.x = -v3.x;
    v3.z = -v3.z;

    std::vector<glm::dvec3> ve0 = {v0, v1, v2};
    std::vector<glm::dvec3> ve1 = {v1, v3, v2};

    glm::dvec3 triangle1Hit = rayTriangle(rayOrigin, rayDirection, ve0);
    glm::dvec3 triangle2Hit = rayTriangle(rayOrigin, rayDirection, ve1);
    /*std::cout << "13\n";
    double height = getGrayscalePixel(heightTexture.data, glm::vec2(fmod(2.5f - sphere.texCoords[hitSegment.x * (X_SEGMENTS + 1) + hitSegment.y].x, 1.0f), 1.0f - sphere.texCoords[hitSegment.x * (X_SEGMENTS + 1) + hitSegment.y].y), glm::vec2(heightTexture.width, heightTexture.height)) / 255.0f * 0.001387f * scale.z;
    std::cout << "14\n";
    if (glm::length(triangle1Hit) < 1e-5)
        triangle2Hit += glm::normalize(triangle2Hit) * height;
    else
        triangle1Hit += glm::normalize(triangle1Hit) * height;
    std::cout << "15\n";*/
    /*glm::dvec3 hitPosition = glm::dvec3(INFINITY);
    double lastt           = INFINITY;
    for (unsigned int x = 0; x < X_SEGMENTS; x++)
    {
        for (unsigned int y = 0; y < Y_SEGMENTS; y++) 
        {
            
            
            glm::dvec3 u = i1 - i0;
            glm::dvec3 v = i2 - i0;

            glm::dvec3 n = glm::normalize(glm::cross(u, v));

            double t = glm::dot(n, (i0 - rayOrigin)) / glm::dot(n, rayDirection);
            glm::dvec3 rayHit = rayOrigin + t * rayDirection;

            if (glm::length(rayHit) < glm::length(hitPosition) && t >= 0.0 && t < lastt)
            {
                hitPosition = rayHit;
                lastt       = t;
            }
        }
    }*/

    //return rayOrigin + raySphere(rayOrigin, glm::dvec3(0.0), scale.x + 15000.0, rayDirection).x * rayDirection;

    //return v0;

    planetVertices[planetIndex] = sphere.positions;

    if (glm::length(triangle1Hit) < 1e-5)
        return triangle2Hit;
    else
        return triangle1Hit;
}
