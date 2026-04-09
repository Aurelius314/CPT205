#define FREEGLUT_STATIC
#include <GL/freeglut.h>
#include <cmath>
#include <functional>
#include <random>
#include <vector>
#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <cstdio>
#include <cstring>
#include <stdio.h>
#include <stdlib.h>
#include <windows.h>

using namespace std;
#define PI 3.14159265358979323846
//#pragma comment(linker, "/subsystem:\"windows\" /entry:\"mainCRTStartup\"")

// ========== Simple BMP texture loader (24-bit BMP only; PNG will fail and fallback to base color) ==========
class TextureLoader {
public:
    unsigned char* textureData;
    int iWidth, iHeight;

    TextureLoader(const char* filename) : textureData(nullptr), iWidth(0), iHeight(0) {
        // Only attempt to load 24-bit BMP; other formats (including PNG) will fail and use base color
        FILE* f = nullptr;
        fopen_s(&f, filename, "rb");
        if (!f) {
            return;
        }

        BITMAPFILEHEADER fileHeader;
        BITMAPINFOHEADER infoHeader;

        // Read BMP header
        if (fread(&fileHeader, sizeof(BITMAPFILEHEADER), 1, f) != 1 ||
            fread(&infoHeader, sizeof(BITMAPINFOHEADER), 1, f) != 1) {
            fclose(f);
            return;
        }

        // Only support uncompressed 24-bit BMP
        if (fileHeader.bfType != 0x4D42 || infoHeader.biBitCount != 24 || infoHeader.biCompression != BI_RGB) {
            fclose(f);
            return;
        }

        iWidth = infoHeader.biWidth;
        // Height may be negative (top-down BMP), take absolute value
        int srcHeight = infoHeader.biHeight;
        int absHeight = (srcHeight < 0) ? -srcHeight : srcHeight;
        iHeight = absHeight;

        int rowPadded = (iWidth * 3 + 3) & (~3);
        int dataSize = rowPadded * absHeight;
        unsigned char* bgrData = (unsigned char*)malloc(dataSize);
        if (!bgrData) {
            fclose(f);
            return;
        }

        if (fseek(f, fileHeader.bfOffBits, SEEK_SET) != 0 ||
            fread(bgrData, 1, dataSize, f) != (size_t)dataSize) {
            free(bgrData);
            fclose(f);
            return;
        }
        fclose(f);

        // Convert to RGB. If bottom-up (height>0), flip; if top-down (height<0), read in original order
        textureData = new unsigned char[iWidth * absHeight * 3];
        bool flipY = (srcHeight > 0);
        for (int y = 0; y < absHeight; ++y) {
            for (int x = 0; x < iWidth; ++x) {
                int srcIndex = y * rowPadded + x * 3;
                int dstY = flipY ? (absHeight - 1 - y) : y;
                int dstIndex = (dstY * iWidth + x) * 3;
                textureData[dstIndex] = bgrData[srcIndex + 2]; // R
                textureData[dstIndex + 1] = bgrData[srcIndex + 1]; // G
                textureData[dstIndex + 2] = bgrData[srcIndex];     // B
            }
        }

        free(bgrData);
    }

    ~TextureLoader() {
        if (textureData) delete[] textureData;
    }
};

// ========== Texture Management ==========
GLuint buildingTextures[13];  // building0-12
GLuint roofTexture = 0;
// Sci-fi wallpaper textures for four boundary walls
GLuint boundaryWallTextures[4] = { 0, 0, 0, 0 }; // 0:North 1:South 2:East 3:West
// Night sky dome texture
GLuint skyTexture = 0;
bool texturesLoaded = false;

// Load PNG/BMP texture to OpenGL (try multiple paths)
GLuint loadTexture(const char* filename) {
    // Try multiple possible paths
    const char* paths[] = {
        filename,  // Original path (relative or absolute)
        "texture/",  // Relative path 1
        "C:\\Users\\86151\\source\\repos\\assessment2\\assessment2\\texture\\bmp_output\\",  // Absolute path
        "C:\\Users\\86151\\source\\repos\\assessment2\\assessment2\\texture\\",  // Absolute path (no bmp_output subdirectory)
    };

    // Extract filename (remove path part)
    const char* baseName = strrchr(filename, '/');
    if (!baseName) baseName = strrchr(filename, '\\');
    if (baseName) baseName++;
    else baseName = filename;

    GLuint textureID = 0;
    char fullPath[512];

    // Try original path first
    TextureLoader loader(filename);
    if (loader.textureData && loader.iWidth > 0 && loader.iHeight > 0) {
        textureID = 0;
        glGenTextures(1, &textureID);
        glBindTexture(GL_TEXTURE_2D, textureID);

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

        // Pixel data is tightly packed RGB (row width = width*3),
        // set alignment to 1 to avoid driver reading with 4-byte alignment causing crash
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB,
            loader.iWidth, loader.iHeight, 0,
            GL_RGB, GL_UNSIGNED_BYTE, loader.textureData);

        glBindTexture(GL_TEXTURE_2D, 0);
        return textureID;
    }

    // Try other paths
    for (int i = 1; i < 4; i++) {
        // Ensure path ends with separator
        const char* path = paths[i];
        int pathLen = strlen(path);
        bool needsSeparator = (pathLen > 0 && path[pathLen - 1] != '/' && path[pathLen - 1] != '\\');
        if (needsSeparator) {
            sprintf_s(fullPath, sizeof(fullPath), "%s\\%s", path, baseName);
        }
        else {
            sprintf_s(fullPath, sizeof(fullPath), "%s%s", path, baseName);
        }
        TextureLoader loader2(fullPath);
        if (loader2.textureData && loader2.iWidth > 0 && loader2.iHeight > 0) {
            textureID = 0;
            glGenTextures(1, &textureID);
            glBindTexture(GL_TEXTURE_2D, textureID);

            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB,
                loader2.iWidth, loader2.iHeight, 0,
                GL_RGB, GL_UNSIGNED_BYTE, loader2.textureData);

            glBindTexture(GL_TEXTURE_2D, 0);
            return textureID;
        }
    }

    return 0;
}

// Initialize all building textures
void initBuildingTextures() {
    if (texturesLoaded) return;

    char filename[256];

    // Load building0-12 textures (24-bit BMP only; PNG will fail and fallback to base color)
    for (int i = 0; i <= 12; i++) {
        sprintf_s(filename, sizeof(filename), "texture/building%d.bmp", i);
        buildingTextures[i] = loadTexture(filename);
    }

    // Load roof texture
    roofTexture = loadTexture("texture/roofTexture.bmp");

    // Load four boundary wall textures (North, South, East, West order)
    boundaryWallTextures[0] = loadTexture("texture/dangiuz-134.bmp"); // North
    boundaryWallTextures[1] = loadTexture("texture/dangiuz-139.bmp"); // South
    boundaryWallTextures[2] = loadTexture("texture/dangiuz-150.bmp"); // East
    boundaryWallTextures[3] = loadTexture("texture/dangiuz-166.bmp"); // West

    // Load night sky dome texture
    skyTexture = loadTexture("texture/sky.bmp");

    texturesLoaded = true;
}

// NewVegas-style city generation structures
struct VoronoiPoint {
    float x, z;
    VoronoiPoint(float x = 0, float z = 0) : x(x), z(z) {}
};

// Building appearance style
struct BuildingAppearance {
    float wallR, wallG, wallB;          // Wall main color
    float accentR, accentG, accentB;   // Accent color
    float roofR, roofG, roofB;        // Roof color
    float neonR, neonG, neonB;        // Neon light color
    int styleType;                     // Style type (0-12, different appearances)
    bool hasHorizontalLines;           // Has horizontal decorative lines
    bool hasVerticalLines;             // Has vertical decorative lines
    bool hasWindows;                   // Has windows
    BuildingAppearance() : wallR(0.5f), wallG(0.5f), wallB(0.6f),
        accentR(0.4f), accentG(0.4f), accentB(0.5f),
        roofR(0.35f), roofG(0.35f), roofB(0.4f),
        neonR(0.1f), neonG(0.7f), neonB(0.9f),
        styleType(0), hasHorizontalLines(false),
        hasVerticalLines(false), hasWindows(true) {
    }
};

struct BuildingPlot {
    std::vector<VoronoiPoint> outline;  // Plot outline
    float centerX, centerZ;             // Plot center
    float height;                        // Building height
    int floorCount;                      // Floor count
    float baseRadius;                   // Building base radius
    int buildingType;                   // Building type (0=rectangular, 1=polygon)
    BuildingAppearance appearance;      // Building appearance
    float taperFactor;                  // Top taper factor
    bool hasSpire;                      // Has spire
    bool hasNeonBands;                  // Has neon bands
    int neonBandCount;                  // Neon band count
    bool hasBillboard;                  // Has billboard
    float billboardDirection;           // Billboard direction
    BuildingPlot() : centerX(0), centerZ(0), height(0), floorCount(0), baseRadius(0),
        buildingType(0), taperFactor(0.0f), hasSpire(false),
        hasNeonBands(false), neonBandCount(0), hasBillboard(false), billboardDirection(0.0f) {
    }
};

struct Tree {
    float x, z;
    float scale;
    Tree(float x = 0, float z = 0, float scale = 1.0f) : x(x), z(z), scale(scale) {}
};

struct GrassPatch {
    float x1, x2, z1, z2;
    GrassPatch(float x1 = 0, float x2 = 0, float z1 = 0, float z2 = 0) : x1(x1), x2(x2), z1(z1), z2(z2) {}
};

// City generation parameters (NewVegas style)
const float CITY_SIZE = 120.0f;         // City size
const float ROAD_WIDTH = 3.2f;          // Road width
const float BUILDING_MIN_HEIGHT = 6.0f; // Building minimum height
const float BUILDING_MAX_HEIGHT = 32.0f;// Building maximum height
const float PLOT_INSET = 0.8f;          // Plot inset distance
const float BUILDING_DENSITY = 0.8f;    // Building density

// Street coordinates
std::vector<float> streetsOnX;          // Street positions in X direction
std::vector<float> streetsOnZ;          // Street positions in Z direction
std::vector<BuildingPlot> buildingPlots; // Building plots
std::vector<Tree> trees;                // Trees
std::vector<GrassPatch> grassPatches;   // Grass patches
bool cityInitialized = false;
int windowWidth = 800;
int windowHeight = 600;

float robotX = 0, robotZ = 0, robotAngle = 0;

float droneAngle = 0;
bool firstPerson = false;
int lastMouseX, lastMouseY;
float cameraYaw = 0.0f, cameraPitch = 0.4f;
bool mouseLeftDown = false;
float cameraDistance = 40.0f;  // Camera distance for zoom control (initially zoomed out)
// First-person camera parameters (mouse angle and zoom distance)
float fpYaw = 0.0f, fpPitch = 0.0f;   // First-person mouse control angles
float fpDistance = 1.0f;               // First-person zoom in/out along view direction
const float FP_MIN_DIST = 0.2f;
const float FP_MAX_DIST = 10.0f;


void drawDrone() {
    glPushMatrix();
    // Drone position: cruise above city along track with same radius as train
    const float droneRadius = CITY_SIZE * 0.4f;
    const float droneBaseHeight = BUILDING_MAX_HEIGHT * 1.15f;  // Slightly above tallest building
    const float droneVerticalAmp = BUILDING_MAX_HEIGHT * 0.15f; // Vertical oscillation amplitude
    float droneX = droneRadius * cos(droneAngle * 0.8f);
    float droneZ = droneRadius * sin(droneAngle * 0.8f);
    float droneY = droneBaseHeight + sin(droneAngle * 1.5f) * droneVerticalAmp;
    glTranslatef(droneX, droneY, droneZ);

    // Quadcopter parameters
    // Enlarged overall size
    const float armLength = 2.4f;      // Arm length (from center to motor)
    const float bodySize = 1.15f;      // Central body size
    const float bodyHeight = 0.3f;     // Central body height
    const float motorRadius = 0.24f;   // Motor radius
    const float motorHeight = 0.45f;   // Motor height
    const float propRadius = 0.75f;    // Propeller radius
    const float propThickness = 0.06f; // Propeller thickness
    const float armThickness = 0.14f;  // Arm thickness

    // Central platform (main body, flat disc shape)
    glColor3f(0.25f, 0.25f, 0.3f);
    glPushMatrix();
    glTranslatef(0, bodyHeight * 0.5f, 0);
    glRotatef(90, 1, 0, 0);
    glutSolidCylinder(bodySize * 0.8f, bodyHeight, 16, 1);
    glPopMatrix();

    // Central body (vertical cylinder, connects platform and arms)
    glColor3f(0.3f, 0.3f, 0.35f);
    glPushMatrix();
    glTranslatef(0, bodyHeight, 0);
    glRotatef(90, 1, 0, 0);
    glutSolidCylinder(bodySize * 0.3f, bodyHeight * 0.8f, 12, 1);
    glPopMatrix();

    // Four arms and motor positions (X layout)
    float armAngles[4] = { 45.0f, 135.0f, 225.0f, 315.0f }; // Degrees
    float armPositions[4][2];
    for (int i = 0; i < 4; i++) {
        float rad = armAngles[i] * PI / 180.0f;
        armPositions[i][0] = armLength * cos(rad);
        armPositions[i][1] = armLength * sin(rad);
    }

    // Draw four arms and motors
    for (int i = 0; i < 4; i++) {
        glPushMatrix();
        float armX = armPositions[i][0];
        float armZ = armPositions[i][1];

        // Arm (extends from center to motor, flat rectangle)
        glColor3f(0.2f, 0.2f, 0.25f);
        glPushMatrix();
        glTranslatef(armX * 0.5f, bodyHeight * 0.5f, armZ * 0.5f);
        float armAngle = atan2(armZ, armX) * 180.0f / PI;
        glRotatef(armAngle, 0, 1, 0);
        glScalef(armLength, armThickness, armThickness);
        glutSolidCube(1.0f);
        glPopMatrix();

        // Motor mount (at arm end)
        glColor3f(0.35f, 0.35f, 0.4f);
        glPushMatrix();
        glTranslatef(armX, bodyHeight * 0.3f, armZ);
        glScalef(0.2f, 0.15f, 0.2f);
        glutSolidCube(1.0f);
        glPopMatrix();

        // Motor (vertical cylinder)
        glColor3f(0.4f, 0.4f, 0.45f);
        glPushMatrix();
        glTranslatef(armX, bodyHeight + motorHeight * 0.5f, armZ);
        glRotatef(90, 1, 0, 0);
        glutSolidCylinder(motorRadius, motorHeight, 12, 1);
        glPopMatrix();

        // Motor top (small disc)
        glColor3f(0.5f, 0.5f, 0.5f);
        glPushMatrix();
        glTranslatef(armX, bodyHeight + motorHeight, armZ);
        glRotatef(90, 1, 0, 0);
        glutSolidCylinder(motorRadius * 0.8f, 0.05f, 12, 1);
        glPopMatrix();

        // Propeller (rotating animation, above motor)
        glColor3f(0.85f, 0.85f, 0.9f);
        glPushMatrix();
        glTranslatef(armX, bodyHeight + motorHeight + propThickness * 0.5f, armZ);
        glRotatef(droneAngle * 500.0f, 0, 1, 0); // Fast rotation
        glRotatef(90, 1, 0, 0);
        glutSolidCylinder(propRadius, propThickness, 16, 1);
        glPopMatrix();

        // ===================== Suspended cargo (delivery boxes) =====================
        // Hang a thin cable from below motor, with a small cargo box at the end
        float cableLength = 1.25f * bodySize;
        float boxSize = 0.75f;

        // Cable
        glColor3f(0.2f, 0.2f, 0.2f);
        glPushMatrix();
        glTranslatef(armX, bodyHeight - 0.1f, armZ);
        glRotatef(90, 1, 0, 0);
        glutSolidCylinder(0.04f, cableLength, 10, 1);
        glPopMatrix();

        // Cargo box body
        glPushMatrix();
        glTranslatef(armX, bodyHeight - cableLength - boxSize * 0.5f, armZ);
        glScalef(boxSize, boxSize * 0.7f, boxSize);
        glColor3f(0.9f, 0.7f, 0.2f); // Yellow delivery box
        glutSolidCube(1.0f);
        glPopMatrix();

        // Delivery stripe decoration on box (simple rectangle simulating sticker)
        glColor3f(0.15f, 0.15f, 0.15f);
        glPushMatrix();
        glTranslatef(armX, bodyHeight - cableLength - boxSize * 0.3f, armZ + boxSize * 0.5f + 0.01f);
        glScalef(boxSize * 0.7f, boxSize * 0.2f, 0.03f);
        glutSolidCube(1.0f);
        glPopMatrix();

        glPopMatrix();
    }

    glPopMatrix();
}

static float armAngle = 0;

void update(int value) {
    droneAngle += 0.015f;
    if (droneAngle > 2 * 3.14159) droneAngle = 0;
    armAngle = 45 * sin(droneAngle * 2);
    glutPostRedisplay();
    glutTimerFunc(16, update, 0);
}

void drawTrain() {
    // Train parameters
    const int numCars = 3;           // Number of cars
    const float carLength = 4.2f;    // Car length (larger)
    const float carWidth = 2.1f;     // Car width (larger)
    const float carHeight = 2.6f;    // Car height (larger)
    const float carGap = 0.35f;      // Car spacing
    const float windowHeight = 1.0f; // Window height (scaled with car)
    const float windowWidth = 0.7f;  // Window width
    const float levitationHeight = 0.55f; // Levitation device height
    const float trackRadius = CITY_SIZE * 0.4f;  // Track radius: around entire building cluster
    const float trainY = BUILDING_MAX_HEIGHT * 0.95f;        // Levitation height: slightly above most rooftops

    // Calculate angle offset for each car on track
    // Distance between car centers = car length + gap
    float carSpacing = carLength + carGap;
    // On circular track, angle (radians) = arc length / radius
    float angleOffset = carSpacing / trackRadius;

    // Draw each car (connected end to end)
    for (int i = 0; i < numCars; i++) {
        // Calculate car angle on track (head at droneAngle, subsequent cars offset backward)
        float carAngle = droneAngle * 0.7f - i * angleOffset;

        // Calculate car position on track
        float carX = trackRadius * cos(carAngle);
        float carZ = trackRadius * sin(carAngle);

        glPushMatrix();
        glTranslatef(carX, trainY, carZ);
        // Car maintains fixed orientation, no rotation

        // ========== Car body (sci-fi color scheme) ==========
        if (i == 0) {
            // Head: deep blue-gray body + silver decoration
            glColor3f(0.15f, 0.2f, 0.3f);  // Deep blue-gray
            glPushMatrix();
            glScalef(carLength, carHeight, carWidth);
            glutSolidCube(1.0f);
            glPopMatrix();

            // Head front (sharper streamlined shape)
            glColor3f(0.2f, 0.25f, 0.35f);
            glPushMatrix();
            glTranslatef(carLength * 0.5f, 0, 0);
            glRotatef(90, 0, 1, 0);
            glutSolidCone(carWidth * 0.5f, carLength * 0.4f, 12, 1);
            glPopMatrix();

            // LED strip at head front (glowing blue)
            glDisable(GL_LIGHTING);
            glColor3f(0.2f, 0.6f, 1.0f);  // Bright blue
            glPushMatrix();
            glTranslatef(carLength * 0.5f + 0.01f, carHeight * 0.3f, 0);
            glScalef(0.05f, 0.15f, carWidth * 0.6f);
            glutSolidCube(1.0f);
            glPopMatrix();
            glEnable(GL_LIGHTING);
        }
        else {
            // Regular car: deep blue-gray
            glColor3f(0.15f, 0.2f, 0.3f);
            glPushMatrix();
            glScalef(carLength, carHeight, carWidth);
            glutSolidCube(1.0f);
            glPopMatrix();
        }

        // ========== Car top (with sci-fi decoration) ==========
        glColor3f(0.12f, 0.17f, 0.25f);  // Slightly darker top
        glPushMatrix();
        glTranslatef(0, carHeight * 0.5f + 0.12f, 0);
        glScalef(carLength * 0.92f, 0.18f, carWidth * 0.92f);
        glutSolidCube(1.0f);
        glPopMatrix();

        // Roof LED strip (along top edge)
        glDisable(GL_LIGHTING);
        glColor3f(0.1f, 0.8f, 0.9f);  // Cyan LED
        glPushMatrix();
        glTranslatef(0, carHeight * 0.5f + 0.21f, carWidth * 0.46f);
        glScalef(carLength * 0.9f, 0.03f, 0.05f);
        glutSolidCube(1.0f);
        glPopMatrix();
        glEnable(GL_LIGHTING);

        // ========== Detailed windows (with frame and interior lights) ==========
        int numWindows = (i == 0) ? 1 : 2;
        float windowSpacing = carLength / (numWindows + 1);
        for (int w = 0; w < numWindows; w++) {
            float winX = -carLength * 0.5f + (w + 1) * windowSpacing;

            // Window frame (dark metal)
            glColor3f(0.1f, 0.1f, 0.15f);
            glPushMatrix();
            glTranslatef(winX, carHeight * 0.2f, carWidth * 0.5f + 0.02f);
            glScalef(windowWidth + 0.08f, windowHeight + 0.08f, 0.06f);
            glutSolidCube(1.0f);
            glPopMatrix();

            // Window glass (with interior warm light)
            glDisable(GL_LIGHTING);
            glColor3f(0.4f, 0.6f, 0.85f);  // Light blue glass
            glPushMatrix();
            glTranslatef(winX, carHeight * 0.2f, carWidth * 0.5f + 0.025f);
            glScalef(windowWidth, windowHeight, 0.03f);
            glutSolidCube(1.0f);
            glPopMatrix();

            // Window interior light (warm yellow)
            glColor3f(0.95f, 0.85f, 0.6f);
            glPushMatrix();
            glTranslatef(winX, carHeight * 0.2f, carWidth * 0.5f + 0.01f);
            glScalef(windowWidth * 0.7f, windowHeight * 0.7f, 0.02f);
            glutSolidCube(1.0f);
            glPopMatrix();
            glEnable(GL_LIGHTING);
        }

        // ========== Sci-fi decorative lines on car side ==========
        glDisable(GL_LIGHTING);
        glColor3f(0.3f, 0.7f, 0.9f);  // Cyan decorative line
        // Horizontal decorative lines (top and bottom)
        for (int line = 0; line < 2; line++) {
            float lineY = (line == 0) ? carHeight * 0.35f : -carHeight * 0.35f;
            glPushMatrix();
            glTranslatef(0, lineY, carWidth * 0.5f + 0.01f);
            glScalef(carLength * 0.85f, 0.02f, 0.03f);
            glutSolidCube(1.0f);
            glPopMatrix();
        }
        glEnable(GL_LIGHTING);

        // ========== Levitation device (more sci-fi design) ==========
        for (int susp = 0; susp < 2; susp++) {
            float suspX = (susp == 0) ? -carLength * 0.3f : carLength * 0.3f;

            // Levitator body (streamlined, metallic)
            glColor3f(0.25f, 0.3f, 0.4f);
            glPushMatrix();
            glTranslatef(suspX, -carHeight * 0.5f - levitationHeight * 0.5f, 0);
            glScalef(0.35f, levitationHeight, 0.35f);
            glutSolidCube(1.0f);
            glPopMatrix();

            // Levitator bottom (energy core)
            glDisable(GL_LIGHTING);
            glColor3f(0.2f, 0.7f, 1.0f);  // Bright blue energy
            glPushMatrix();
            glTranslatef(suspX, -carHeight * 0.5f - levitationHeight, 0);
            glScalef(0.2f, 0.15f, 0.2f);
            glutSolidSphere(1.0f, 12, 12);
            glPopMatrix();
            glEnable(GL_LIGHTING);

            // Multi-layer levitation energy rings (rotating animation)
            float ringPhase = droneAngle * 2.0f + susp * PI;
            for (int ring = 0; ring < 3; ring++) {
                float ringRadius = 0.12f + ring * 0.04f;
                float ringY = -carHeight * 0.5f - levitationHeight - 0.05f - ring * 0.08f;
                glDisable(GL_LIGHTING);
                glColor4f(0.3f, 0.8f, 1.0f, 0.6f - ring * 0.15f);  // Fade effect
                glPushMatrix();
                glTranslatef(suspX, ringY, 0);
                glRotatef(ringPhase * 30.0f + ring * 60.0f, 0, 1, 0);  // Rotation animation
                glRotatef(90, 1, 0, 0);
                glutSolidTorus(0.03f, ringRadius, 8, 8);
                glPopMatrix();
                glEnable(GL_LIGHTING);
            }
        }

        // ========== Head special decoration (first car only) ==========
        if (i == 0) {
            // Head sensor/antenna
            glColor3f(0.3f, 0.35f, 0.4f);
            glPushMatrix();
            glTranslatef(carLength * 0.4f, carHeight * 0.5f + 0.2f, 0);
            glRotatef(90, 1, 0, 0);
            glutSolidCylinder(0.05f, 0.3f, 8, 1);
            glPopMatrix();

            // Sci-fi identifier on head side (small square decoration)
            glDisable(GL_LIGHTING);
            glColor3f(0.9f, 0.7f, 0.2f);  // Gold identifier
            for (int deco = 0; deco < 3; deco++) {
                glPushMatrix();
                glTranslatef(carLength * 0.2f - deco * 0.15f, carHeight * 0.1f, carWidth * 0.5f + 0.01f);
                glScalef(0.08f, 0.08f, 0.03f);
                glutSolidCube(1.0f);
                glPopMatrix();
            }
            glEnable(GL_LIGHTING);
        }

        // ========== Connector between cars (sci-fi design) ==========
        if (i > 0) {
            // Connector body
            glColor3f(0.2f, 0.25f, 0.3f);
            glPushMatrix();
            glTranslatef(-carLength * 0.5f - carGap * 0.5f, carHeight * 0.3f, 0);
            glScalef(carGap, 0.45f, 0.35f);
            glutSolidCube(1.0f);
            glPopMatrix();

            // Energy flow effect on connector (LED strip)
            glDisable(GL_LIGHTING);
            glColor3f(0.4f, 0.9f, 1.0f);
            glPushMatrix();
            glTranslatef(-carLength * 0.5f - carGap * 0.5f, carHeight * 0.3f, 0.18f);
            glScalef(carGap * 0.8f, 0.05f, 0.02f);
            glutSolidCube(1.0f);
            glPopMatrix();
            glEnable(GL_LIGHTING);
        }

        glPopMatrix();
    }
}

void drawRobot(float armAngle) {
    glPushMatrix();
    glTranslatef(0, 0, 0);

    // Use time variable to create glowing animation effect
    float glowIntensity = 0.7f + 0.3f * sin(droneAngle * 4.0f);
    float pulseIntensity = 0.5f + 0.5f * sin(droneAngle * 2.0f);

    // ========== Torso (energy core and glowing panels) ==========
    // Torso body (from y=-1.0 to y=1.0, height 2) - bright blue
    glColor3f(0.2f, 0.5f, 0.9f); // Bright blue
    glPushMatrix();
    glScalef(1.1f, 2.0f, 0.6f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Chest armor plate (layered design, connects to head) - bright blue
    glColor3f(0.25f, 0.55f, 0.95f);
    glPushMatrix();
    glTranslatef(0, 1.2f, 0);
    glScalef(1.15f, 0.3f, 0.65f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Neck connector (connects head and torso) - bright blue
    glColor3f(0.22f, 0.52f, 0.92f);
    glPushMatrix();
    glTranslatef(0, 1.0f, 0);
    glScalef(0.7f, 0.3f, 0.5f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Energy core (chest center, glowing) - bright cyan glow
    float coreGlow = pulseIntensity;
    glColor3f(0.1f * coreGlow, 0.9f * coreGlow, 1.0f * coreGlow);
    glPushMatrix();
    glTranslatef(0, 0.5f, 0.32f);
    glutSolidSphere(0.25f, 12, 12);
    glPopMatrix();
    // Energy core outer ring - bright cyan
    glColor3f(0.2f, 0.8f, 1.0f);
    glPushMatrix();
    glTranslatef(0, 0.5f, 0.32f);
    glRotatef(90, 1, 0, 0);
    glutSolidTorus(0.05f, 0.3f, 8, 16);
    glPopMatrix();

    // Chest glowing panels (left and right) - bright cyan glow
    glColor3f(0.1f * glowIntensity, 0.85f * glowIntensity, 1.0f * glowIntensity);
    glPushMatrix();
    glTranslatef(-0.4f, 0.3f, 0.32f);
    glScalef(0.25f, 0.4f, 0.05f);
    glutSolidCube(1.0f);
    glPopMatrix();
    glPushMatrix();
    glTranslatef(0.4f, 0.3f, 0.32f);
    glScalef(0.25f, 0.4f, 0.05f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Shoulder connectors (left and right, connect arms) - bright blue
    glColor3f(0.22f, 0.52f, 0.92f);
    // Right shoulder connector
    glPushMatrix();
    glTranslatef(0.85f, 0.8f, 0);
    glScalef(0.4f, 0.6f, 0.55f);
    glutSolidCube(1.0f);
    glPopMatrix();
    // Left shoulder connector
    glPushMatrix();
    glTranslatef(-0.85f, 0.8f, 0);
    glScalef(0.4f, 0.6f, 0.55f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Waist armor ring - bright blue
    glColor3f(0.18f, 0.48f, 0.88f);
    glPushMatrix();
    glTranslatef(0, -0.8f, 0);
    glRotatef(90, 1, 0, 0);
    glutSolidTorus(0.1f, 0.7f, 8, 16);
    glPopMatrix();

    // Hip connectors (left and right, connect legs) - bright blue
    glColor3f(0.22f, 0.52f, 0.92f);
    // Right hip connector
    glPushMatrix();
    glTranslatef(0.45f, -1.0f, 0);
    glScalef(0.5f, 0.4f, 0.55f);
    glutSolidCube(1.0f);
    glPopMatrix();
    // Left hip connector
    glPushMatrix();
    glTranslatef(-0.45f, -1.0f, 0);
    glScalef(0.5f, 0.4f, 0.55f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Waist glowing points (four: front, back, left, right) - bright cyan glow
    glColor3f(0.1f, 0.9f, 1.0f);
    for (int i = 0; i < 4; i++) {
        float angle = i * PI / 2.0f;
        glPushMatrix();
        glTranslatef(0.6f * cos(angle), -0.8f, 0.6f * sin(angle));
        glutSolidSphere(0.08f, 6, 6);
        glPopMatrix();
    }

    // Torso side heat sinks - deep blue
    glColor3f(0.15f, 0.4f, 0.75f);
    for (int i = 0; i < 3; i++) {
        glPushMatrix();
        glTranslatef(-0.6f, -0.5f + i * 0.5f, 0);
        glScalef(0.15f, 0.08f, 0.6f);
        glutSolidCube(1.0f);
        glPopMatrix();
        glPushMatrix();
        glTranslatef(0.6f, -0.5f + i * 0.5f, 0);
        glScalef(0.15f, 0.08f, 0.6f);
        glutSolidCube(1.0f);
        glPopMatrix();
    }

    // ========== Head (futuristic design, connects to torso top) ==========
    glPushMatrix();
    glTranslatef(0, 1.55f, 0); // Head center, connected to neck connector top (neck top at y=1.15)

    // Head body (bright blue, rounded effect)
    glColor3f(0.2f, 0.5f, 0.9f); // Bright blue
    glPushMatrix();
    glScalef(0.85f, 0.8f, 0.85f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Head top armor plate - bright blue
    glColor3f(0.25f, 0.55f, 0.95f);
    glPushMatrix();
    glTranslatef(0, 0.3f, 0);
    glScalef(0.9f, 0.15f, 0.9f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Antenna (head top) - bright blue
    glColor3f(0.22f, 0.52f, 0.92f);
    glPushMatrix();
    glTranslatef(0, 0.55f, 0);
    glScalef(0.08f, 0.4f, 0.08f);
    glutSolidCube(1.0f);
    glPopMatrix();
    // Antenna top glowing point - bright cyan glow
    glColor3f(0.1f, 0.9f, 1.0f); // Bright cyan glow
    glPushMatrix();
    glTranslatef(0, 0.75f, 0);
    glutSolidSphere(0.1f, 8, 8);
    glPopMatrix();

    // LED eyes (left and right, glowing effect) - bright cyan glow
    float eyeGlow = glowIntensity;
    glColor3f(0.1f * eyeGlow, 0.9f * eyeGlow, 1.0f * eyeGlow); // Bright cyan LED
    // Left eye
    glPushMatrix();
    glTranslatef(-0.2f, 0.05f, 0.45f);
    glScalef(0.15f, 0.2f, 0.1f);
    glutSolidCube(1.0f);
    glPopMatrix();
    // Right eye
    glPushMatrix();
    glTranslatef(0.2f, 0.05f, 0.45f);
    glScalef(0.15f, 0.2f, 0.1f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Face sensor panel (center) - deep blue
    glColor3f(0.15f, 0.4f, 0.75f);
    glPushMatrix();
    glTranslatef(0, -0.2f, 0.45f);
    glScalef(0.3f, 0.15f, 0.08f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Head side heat sinks - deep blue
    glColor3f(0.15f, 0.4f, 0.75f);
    for (int i = 0; i < 3; i++) {
        glPushMatrix();
        glTranslatef(-0.45f, -0.3f + i * 0.2f, 0);
        glScalef(0.1f, 0.05f, 0.85f);
        glutSolidCube(1.0f);
        glPopMatrix();
    }
    for (int i = 0; i < 3; i++) {
        glPushMatrix();
        glTranslatef(0.45f, -0.3f + i * 0.2f, 0);
        glScalef(0.1f, 0.05f, 0.85f);
        glutSolidCube(1.0f);
        glPopMatrix();
    }

    glPopMatrix(); // Head end

    // ========== Right arm (with joints and glowing lines, starts from shoulder connector) ==========
    glPushMatrix();
    glTranslatef(1.05f, 0.8f, 0); // Start from shoulder connector center
    glRotatef(armAngle, 1, 0, 0);

    // Shoulder joint (spherical, fused with connector) - bright blue
    glColor3f(0.22f, 0.52f, 0.92f);
    glPushMatrix();
    glTranslatef(0, 0, 0);
    glutSolidSphere(0.32f, 12, 12);
    glPopMatrix();

    // Upper arm - bright blue
    glColor3f(0.2f, 0.5f, 0.9f);
    glPushMatrix();
    glTranslatef(0, -0.8f, 0);
    glScalef(0.45f, 1.2f, 0.45f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Upper arm glowing line - bright cyan glow
    glColor3f(0.1f * glowIntensity, 0.85f * glowIntensity, 1.0f * glowIntensity);
    glPushMatrix();
    glTranslatef(0.25f, -0.8f, 0);
    glScalef(0.1f, 1.2f, 0.1f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Elbow joint - bright blue
    glColor3f(0.22f, 0.52f, 0.92f);
    glPushMatrix();
    glTranslatef(0, -1.6f, 0);
    glutSolidSphere(0.3f, 10, 10);
    glPopMatrix();

    // Forearm - bright blue
    glColor3f(0.2f, 0.5f, 0.9f);
    glPushMatrix();
    glTranslatef(0, -2.4f, 0);
    glScalef(0.4f, 1.0f, 0.4f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Forearm glowing line - bright cyan glow
    glColor3f(0.1f * glowIntensity, 0.85f * glowIntensity, 1.0f * glowIntensity);
    glPushMatrix();
    glTranslatef(0.22f, -2.4f, 0);
    glScalef(0.08f, 1.0f, 0.08f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Hand (energy cannon/tool) - bright blue
    glColor3f(0.22f, 0.52f, 0.92f);
    glPushMatrix();
    glTranslatef(0, -3.1f, 0);
    glScalef(0.35f, 0.3f, 0.35f);
    glutSolidCube(1.0f);
    glPopMatrix();
    // Hand energy port (glowing) - bright cyan glow
    glColor3f(0.1f * coreGlow, 0.9f * coreGlow, 1.0f * coreGlow);
    glPushMatrix();
    glTranslatef(0, -3.1f, 0.2f);
    glScalef(0.2f, 0.2f, 0.1f);
    glutSolidCube(1.0f);
    glPopMatrix();

    glPopMatrix(); // Right arm end

    // ========== Left arm (mirror design, starts from shoulder connector) ==========
    glPushMatrix();
    glTranslatef(-1.05f, 0.8f, 0); // Start from shoulder connector center
    glRotatef(-armAngle, 1, 0, 0);

    // Shoulder joint (spherical, fused with connector) - bright blue
    glColor3f(0.22f, 0.52f, 0.92f);
    glPushMatrix();
    glutSolidSphere(0.32f, 12, 12);
    glPopMatrix();

    // Upper arm - bright blue
    glColor3f(0.2f, 0.5f, 0.9f);
    glPushMatrix();
    glTranslatef(0, -0.8f, 0);
    glScalef(0.45f, 1.2f, 0.45f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Upper arm glowing line - bright cyan glow
    glColor3f(0.1f * glowIntensity, 0.85f * glowIntensity, 1.0f * glowIntensity);
    glPushMatrix();
    glTranslatef(-0.25f, -0.8f, 0);
    glScalef(0.1f, 1.2f, 0.1f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Elbow joint - bright blue
    glColor3f(0.22f, 0.52f, 0.92f);
    glPushMatrix();
    glTranslatef(0, -1.6f, 0);
    glutSolidSphere(0.3f, 10, 10);
    glPopMatrix();

    // Forearm - bright blue
    glColor3f(0.2f, 0.5f, 0.9f);
    glPushMatrix();
    glTranslatef(0, -2.4f, 0);
    glScalef(0.4f, 1.0f, 0.4f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Forearm glowing line - bright cyan glow
    glColor3f(0.1f * glowIntensity, 0.85f * glowIntensity, 1.0f * glowIntensity);
    glPushMatrix();
    glTranslatef(-0.22f, -2.4f, 0);
    glScalef(0.08f, 1.0f, 0.08f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Hand - bright blue
    glColor3f(0.22f, 0.52f, 0.92f);
    glPushMatrix();
    glTranslatef(0, -3.1f, 0);
    glScalef(0.35f, 0.3f, 0.35f);
    glutSolidCube(1.0f);
    glPopMatrix();
    // Hand energy port - bright cyan glow
    glColor3f(0.1f * coreGlow, 0.9f * coreGlow, 1.0f * coreGlow);
    glPushMatrix();
    glTranslatef(0, -3.1f, 0.2f);
    glScalef(0.2f, 0.2f, 0.1f);
    glutSolidCube(1.0f);
    glPopMatrix();

    glPopMatrix(); // Left arm end

    // ========== Left leg (with thruster, starts from hip connector) ==========
    glPushMatrix();
    glTranslatef(-0.45f, -1.2f, 0); // Start from hip connector bottom
    glRotatef(-armAngle, 1, 0, 0);

    // Hip joint (spherical, fused with connector) - bright blue
    glColor3f(0.22f, 0.52f, 0.92f);
    glPushMatrix();
    glTranslatef(0, 0, 0);
    glutSolidSphere(0.35f, 12, 12);
    glPopMatrix();

    // Thigh - bright blue
    glColor3f(0.2f, 0.5f, 0.9f);
    glPushMatrix();
    glTranslatef(0, -0.9f, 0);
    glScalef(0.5f, 1.5f, 0.5f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Thigh glowing line - bright cyan glow
    glColor3f(0.1f * glowIntensity, 0.85f * glowIntensity, 1.0f * glowIntensity);
    glPushMatrix();
    glTranslatef(-0.26f, -0.9f, 0);
    glScalef(0.1f, 1.5f, 0.1f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Knee joint - bright blue
    glColor3f(0.22f, 0.52f, 0.92f);
    glPushMatrix();
    glTranslatef(0, -1.9f, 0);
    glutSolidSphere(0.35f, 10, 10);
    glPopMatrix();

    // Shin - bright blue
    glColor3f(0.2f, 0.5f, 0.9f);
    glPushMatrix();
    glTranslatef(0, -2.7f, 0);
    glScalef(0.45f, 1.2f, 0.45f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Shin glowing line - bright cyan glow
    glColor3f(0.1f * glowIntensity, 0.85f * glowIntensity, 1.0f * glowIntensity);
    glPushMatrix();
    glTranslatef(-0.23f, -2.7f, 0);
    glScalef(0.08f, 1.2f, 0.08f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Foot thruster (futuristic) - deep blue
    glColor3f(0.18f, 0.48f, 0.88f);
    glPushMatrix();
    glTranslatef(0, -3.5f, 0);
    glScalef(0.5f, 0.3f, 0.8f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Thruster nozzle (glowing, bottom) - bright cyan glow
    float thrusterGlow = pulseIntensity * 0.8f;
    glColor3f(0.1f * thrusterGlow, 0.9f * thrusterGlow, 1.0f * thrusterGlow);
    glPushMatrix();
    glTranslatef(0, -3.7f, 0);
    glRotatef(90, 1, 0, 0);
    glutSolidCylinder(0.25f, 0.2f, 8, 1);
    glPopMatrix();

    // Foot side thrusters (one on each side) - bright blue
    glColor3f(0.22f, 0.52f, 0.92f);
    glPushMatrix();
    glTranslatef(-0.3f, -3.5f, 0);
    glScalef(0.15f, 0.25f, 0.3f);
    glutSolidCube(1.0f);
    glPopMatrix();
    glPushMatrix();
    glTranslatef(0.3f, -3.5f, 0);
    glScalef(0.15f, 0.25f, 0.3f);
    glutSolidCube(1.0f);
    glPopMatrix();

    glPopMatrix(); // Left leg end

    // ========== Right leg (with thruster, starts from hip connector) ==========
    glPushMatrix();
    glTranslatef(0.45f, -1.2f, 0); // Start from hip connector bottom
    glRotatef(armAngle, 1, 0, 0);

    // Hip joint (spherical, fused with connector) - bright blue
    glColor3f(0.22f, 0.52f, 0.92f);
    glPushMatrix();
    glutSolidSphere(0.35f, 12, 12);
    glPopMatrix();

    // Thigh - bright blue
    glColor3f(0.2f, 0.5f, 0.9f);
    glPushMatrix();
    glTranslatef(0, -0.9f, 0);
    glScalef(0.5f, 1.5f, 0.5f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Thigh glowing line - bright cyan glow
    glColor3f(0.1f * glowIntensity, 0.85f * glowIntensity, 1.0f * glowIntensity);
    glPushMatrix();
    glTranslatef(0.26f, -0.9f, 0);
    glScalef(0.1f, 1.5f, 0.1f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Knee joint - bright blue
    glColor3f(0.22f, 0.52f, 0.92f);
    glPushMatrix();
    glTranslatef(0, -1.9f, 0);
    glutSolidSphere(0.35f, 10, 10);
    glPopMatrix();

    // Shin - bright blue
    glColor3f(0.2f, 0.5f, 0.9f);
    glPushMatrix();
    glTranslatef(0, -2.7f, 0);
    glScalef(0.45f, 1.2f, 0.45f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Shin glowing line - bright cyan glow
    glColor3f(0.1f * glowIntensity, 0.85f * glowIntensity, 1.0f * glowIntensity);
    glPushMatrix();
    glTranslatef(0.23f, -2.7f, 0);
    glScalef(0.08f, 1.2f, 0.08f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Foot thruster - deep blue
    glColor3f(0.18f, 0.48f, 0.88f);
    glPushMatrix();
    glTranslatef(0, -3.5f, 0);
    glScalef(0.5f, 0.3f, 0.8f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Thruster nozzle (glowing) - bright cyan glow
    glColor3f(0.1f * thrusterGlow, 0.9f * thrusterGlow, 1.0f * thrusterGlow);
    glPushMatrix();
    glTranslatef(0, -3.7f, 0);
    glRotatef(90, 1, 0, 0);
    glutSolidCylinder(0.25f, 0.2f, 8, 1);
    glPopMatrix();

    // Foot side thrusters - bright blue
    glColor3f(0.22f, 0.52f, 0.92f);
    glPushMatrix();
    glTranslatef(-0.3f, -3.5f, 0);
    glScalef(0.15f, 0.25f, 0.3f);
    glutSolidCube(1.0f);
    glPopMatrix();
    glPushMatrix();
    glTranslatef(0.3f, -3.5f, 0);
    glScalef(0.15f, 0.25f, 0.3f);
    glutSolidCube(1.0f);
    glPopMatrix();

    glPopMatrix(); // Right leg end

    // ========== Back details (energy backpack) ==========
    // Energy backpack body - deep blue
    glColor3f(0.18f, 0.48f, 0.88f);
    glPushMatrix();
    glTranslatef(0, 0.5f, -0.35f);
    glScalef(0.7f, 1.2f, 0.4f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Energy backpack glowing core - bright cyan glow
    glColor3f(0.1f * coreGlow, 0.9f * coreGlow, 1.0f * coreGlow);
    glPushMatrix();
    glTranslatef(0, 0.5f, -0.55f);
    glutSolidSphere(0.2f, 10, 10);
    glPopMatrix();

    // Back heat sinks - deep blue
    glColor3f(0.15f, 0.4f, 0.75f);
    for (int i = 0; i < 5; i++) {
        glPushMatrix();
        glTranslatef(0, -0.5f + i * 0.4f, -0.35f);
        glScalef(0.7f, 0.05f, 0.4f);
        glutSolidCube(1.0f);
        glPopMatrix();
    }

    glPopMatrix(); // Robot overall end
}

void drawRobotScene() {
    glPushMatrix();
    glTranslatef(robotX, 2, robotZ);
    glRotatef(robotAngle * 180 / 3.14159, 0, 1, 0);
    drawRobot(armAngle);
    glPopMatrix();
}


void keyboard(unsigned char key, int x, int y) {
    float step = 0.5f;

    switch (key) {
    case 'w': case 'W':
        if (firstPerson) {
            float heading = robotAngle + fpYaw;
            robotX += step * sin(heading);
            robotZ -= step * cos(heading);
        }
        else {
            robotX += step * sin(robotAngle);
            robotZ -= step * cos(robotAngle);
        }
        break;
    case 's': case 'S':
        if (firstPerson) {
            float heading = robotAngle + fpYaw;
            robotX -= step * sin(heading);
            robotZ += step * cos(heading);
        }
        else {
            robotX -= step * sin(robotAngle);
            robotZ += step * cos(robotAngle);
        }
        break;
    case 'a': case 'A':
        if (firstPerson) {
            float heading = robotAngle + fpYaw;
            robotX -= step * cos(heading);
            robotZ -= step * sin(heading);
        }
        else {
            robotAngle += 0.1f;
        }
        break;
    case 'd': case 'D':
        if (firstPerson) {
            float heading = robotAngle + fpYaw;
            robotX += step * cos(heading);
            robotZ += step * sin(heading);
        }
        else {
            robotAngle -= 0.1f;
        }
        break;
    case 'v': case 'V':
        if (firstPerson) {
            // exiting first person: align body to view direction
            robotAngle += fpYaw;
            fpYaw = 0.0f;
        }
        else {
            // entering first person: reset relative yaw
            fpYaw = 0.0f;
        }
        firstPerson = !firstPerson;
        break;
    case 'i': case 'I':
        // Zoom in
        cameraDistance -= 1.0f;
        if (cameraDistance < 10.0f) cameraDistance = 10.0f;
        break;
    case 'o': case 'O':
        // Zoom out
        cameraDistance += 1.0f;
        if (cameraDistance > 150.0f) cameraDistance = 150.0f;
        break;
    }
    glutPostRedisplay();
}


void reshape(int w, int h) {
    windowWidth = w;
    windowHeight = h;
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(60.0, (float)w / h, 1.0, 1000.0);
    glMatrixMode(GL_MODELVIEW);
}

void initLighting() {
    // Main light source (sunlight, slanted from above)
    GLfloat light_pos[] = { 20.0, 40.0, 20.0, 1.0 };
    GLfloat white_light[] = { 0.9, 0.9, 0.85, 1.0 };  // Slightly warm white
    GLfloat ambient_light[] = { 0.3, 0.3, 0.35, 1.0 };  // Ambient light (slightly blue, simulates sky)

    glLightfv(GL_LIGHT0, GL_POSITION, light_pos);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, white_light);
    glLightfv(GL_LIGHT0, GL_AMBIENT, ambient_light);
    glLightfv(GL_LIGHT0, GL_SPECULAR, white_light);

    // Auxiliary blue neon light, enhances sci-fi feel
    GLfloat fill_pos[] = { -35.0f, 25.0f, -20.0f, 1.0f };
    GLfloat fill_diffuse[] = { 0.2f, 0.3f, 0.45f, 1.0f };
    GLfloat fill_spec[] = { 0.15f, 0.3f, 0.5f, 1.0f };
    glLightfv(GL_LIGHT1, GL_POSITION, fill_pos);
    glLightfv(GL_LIGHT1, GL_DIFFUSE, fill_diffuse);
    glLightfv(GL_LIGHT1, GL_SPECULAR, fill_spec);
    glEnable(GL_LIGHT1);

    // Enable lighting
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);

    // Enable color material, combine glColor with lighting
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glShadeModel(GL_SMOOTH);
}

// Random number generation helper function
int randomInt(int min, int max) {
    return min + rand() % ((max + 1) - min);
}

float randomFloat(float LO, float HI) {
    return LO + static_cast<float>(rand()) / (static_cast<float>(RAND_MAX / (HI - LO)));
}

// Generate random street coordinates (NewVegas style)
void generateRandomStreetsCoordinates() {
    streetsOnX.clear();
    streetsOnZ.clear();

    // Generate streets in X direction (6-9 streets)
    int nrStreetsOnX = randomInt(6, 9);
    int i = 0;
    while (i < nrStreetsOnX) {
        float x = randomFloat(-CITY_SIZE * 0.4f, CITY_SIZE * 0.4f);
        bool takeIt = true;
        for (auto v : streetsOnX) {
            if (fabs(v - x) < 3.0f) {  // Ensure sufficient street spacing
                takeIt = false;
                break;
            }
        }
        if (takeIt) {
            streetsOnX.push_back(x);
            i++;
        }
    }

    // Generate streets in Z direction (5-9 streets)
    int nrStreetsOnZ = randomInt(5, 9);
    i = 0;
    while (i < nrStreetsOnZ) {
        float z = randomFloat(-CITY_SIZE * 0.4f, CITY_SIZE * 0.4f);
        bool takeIt = true;
        for (auto v : streetsOnZ) {
            if (fabs(v - z) < 3.0f) {
                takeIt = false;
                break;
            }
        }
        if (takeIt) {
            streetsOnZ.push_back(z);
            i++;
        }
    }

    // Sort for subsequent processing
    std::sort(streetsOnX.begin(), streetsOnX.end());
    std::sort(streetsOnZ.begin(), streetsOnZ.end());
}

// Set building appearance style (simulate different appearances of building0-12.png)
void setBuildingAppearance(BuildingAppearance& app, int styleType, float height) {
    app.neonR = 0.15f;
    app.neonG = 0.7f;
    app.neonB = 0.9f;
    switch (styleType) {
    case 1: // Light brick wall style
        app.wallR = 0.75f; app.wallG = 0.7f; app.wallB = 0.65f;
        app.accentR = 0.6f; app.accentG = 0.55f; app.accentB = 0.5f;
        app.roofR = 0.4f; app.roofG = 0.35f; app.roofB = 0.3f;
        app.neonR = 0.9f; app.neonG = 0.6f; app.neonB = 0.2f;
        app.hasHorizontalLines = true;
        app.hasWindows = true;
        break;
    case 2: // Dark brick wall style
        app.wallR = 0.55f; app.wallG = 0.45f; app.wallB = 0.4f;
        app.accentR = 0.45f; app.accentG = 0.35f; app.accentB = 0.3f;
        app.roofR = 0.3f; app.roofG = 0.25f; app.roofB = 0.2f;
        app.hasHorizontalLines = true;
        app.hasWindows = true;
        break;
    case 3: // Light gray concrete style
        app.wallR = 0.7f; app.wallG = 0.7f; app.wallB = 0.72f;
        app.accentR = 0.6f; app.accentG = 0.6f; app.accentB = 0.62f;
        app.roofR = 0.4f; app.roofG = 0.4f; app.roofB = 0.42f;
        app.hasVerticalLines = true;
        app.hasWindows = true;
        break;
    case 4: // Warm yellow style
        app.wallR = 0.8f; app.wallG = 0.75f; app.wallB = 0.65f;
        app.accentR = 0.7f; app.accentG = 0.65f; app.accentB = 0.55f;
        app.roofR = 0.5f; app.roofG = 0.45f; app.roofB = 0.35f;
        app.hasHorizontalLines = true;
        app.hasWindows = true;
        break;
    case 5: // Blue-gray modern style
        app.wallR = 0.5f; app.wallG = 0.55f; app.wallB = 0.6f;
        app.accentR = 0.4f; app.accentG = 0.45f; app.accentB = 0.5f;
        app.roofR = 0.3f; app.roofG = 0.35f; app.roofB = 0.4f;
        app.hasVerticalLines = true;
        app.hasWindows = true;
        app.neonR = 0.15f; app.neonG = 0.8f; app.neonB = 1.0f;
        break;
    case 6: // Cream white style
        app.wallR = 0.85f; app.wallG = 0.82f; app.wallB = 0.78f;
        app.accentR = 0.75f; app.accentG = 0.72f; app.accentB = 0.68f;
        app.roofR = 0.5f; app.roofG = 0.47f; app.roofB = 0.43f;
        app.hasHorizontalLines = true;
        app.hasWindows = true;
        break;
    case 7: // Dark gray high-rise style
        app.wallR = 0.45f; app.wallG = 0.48f; app.wallB = 0.5f;
        app.accentR = 0.35f; app.accentG = 0.38f; app.accentB = 0.4f;
        app.roofR = 0.25f; app.roofG = 0.28f; app.roofB = 0.3f;
        app.hasVerticalLines = true;
        app.hasWindows = true;
        break;
    case 8: // Red-brown style
        app.wallR = 0.65f; app.wallG = 0.5f; app.wallB = 0.45f;
        app.accentR = 0.55f; app.accentG = 0.4f; app.accentB = 0.35f;
        app.roofR = 0.4f; app.roofG = 0.3f; app.roofB = 0.25f;
        app.hasHorizontalLines = true;
        app.hasWindows = true;
        app.neonR = 1.0f; app.neonG = 0.35f; app.neonB = 0.15f;
        break;
    case 9: // Light blue style
        app.wallR = 0.6f; app.wallG = 0.65f; app.wallB = 0.7f;
        app.accentR = 0.5f; app.accentG = 0.55f; app.accentB = 0.6f;
        app.roofR = 0.35f; app.roofG = 0.4f; app.roofB = 0.45f;
        app.hasVerticalLines = true;
        app.hasWindows = true;
        break;
    case 10: // Gray-green style
        app.wallR = 0.55f; app.wallG = 0.6f; app.wallB = 0.58f;
        app.accentR = 0.45f; app.accentG = 0.5f; app.accentB = 0.48f;
        app.roofR = 0.3f; app.roofG = 0.35f; app.roofB = 0.33f;
        app.hasHorizontalLines = true;
        app.hasWindows = true;
        break;
    case 11: // Deep blue style
        app.wallR = 0.4f; app.wallG = 0.45f; app.wallB = 0.55f;
        app.accentR = 0.3f; app.accentG = 0.35f; app.accentB = 0.45f;
        app.roofR = 0.2f; app.roofG = 0.25f; app.roofB = 0.35f;
        app.hasVerticalLines = true;
        app.hasWindows = true;
        app.neonR = 0.15f; app.neonG = 0.5f; app.neonB = 1.0f;
        break;
    case 12: // Cream yellow style
        app.wallR = 0.8f; app.wallG = 0.78f; app.wallB = 0.7f;
        app.accentR = 0.7f; app.accentG = 0.68f; app.accentB = 0.6f;
        app.roofR = 0.5f; app.roofG = 0.48f; app.roofB = 0.4f;
        app.hasHorizontalLines = true;
        app.hasWindows = true;
        break;
    default: // Default gray style
        app.wallR = 0.6f; app.wallG = 0.6f; app.wallB = 0.65f;
        app.accentR = 0.5f; app.accentG = 0.5f; app.accentB = 0.55f;
        app.roofR = 0.35f; app.roofG = 0.35f; app.roofB = 0.4f;
        app.hasWindows = true;
        app.neonR = 0.2f; app.neonG = 0.9f; app.neonB = 0.8f;
        break;
    }
}

std::vector<VoronoiPoint> scaleOutline(const std::vector<VoronoiPoint>& outline, float centerX, float centerZ, float scale) {
    std::vector<VoronoiPoint> scaled;
    scaled.reserve(outline.size());
    for (const auto& v : outline) {
        scaled.emplace_back(
            centerX + (v.x - centerX) * scale,
            centerZ + (v.z - centerZ) * scale
        );
    }
    return scaled;
}

// Generate building in specified area
BuildingPlot generateBuildingBetweenCoord(float x1, float x2, float z1, float z2) {
    float distX = fabs(x2 - x1);
    float distZ = fabs(z2 - z1);
    float minDist = std::min(distX, distZ);

    if (minDist < 2.0f) return BuildingPlot();  // Area too small, don't generate building

    BuildingPlot plot;
    plot.centerX = (x1 + x2) * 0.5f;
    plot.centerZ = (z1 + z2) * 0.5f;

    // Randomly decide building type and size
    plot.buildingType = randomInt(0, 1);  // 0=rectangular, 1=polygon
    plot.baseRadius = minDist * 0.35f;
    if (plot.baseRadius > 3.0f) plot.baseRadius = 3.0f;

    // Random height and floor count
    plot.height = BUILDING_MIN_HEIGHT + randomFloat(0, 1) * (BUILDING_MAX_HEIGHT - BUILDING_MIN_HEIGHT);
    plot.floorCount = (plot.height > 15.0f) ? randomInt(1, 3) : 0;
    plot.taperFactor = (plot.height > 15.0f) ? randomFloat(0.05f, 0.3f) : randomFloat(0.0f, 0.1f);
    // No longer use cylindrical/conical spires on building tops, keep skyline clean
    plot.hasSpire = false;
    plot.hasNeonBands = (randomFloat(0, 1) < 0.65f);
    plot.neonBandCount = plot.hasNeonBands ? randomInt(1, 3) : 0;
    plot.hasBillboard = (plot.height > 12.0f && randomFloat(0, 1) < 0.3f);
    plot.billboardDirection = randomFloat(0.0f, 2.0f * PI);

    // Assign appearance style to building: only use some available textures (0,1,2,3,6,7,8,12)
    // Generate stable pseudo-random seed from position and height
    int styleSeed = (int)fabs(plot.centerX * 73.0f + plot.centerZ * 41.0f + plot.height * 11.0f);
    const int availableStyles[8] = { 0, 1, 2, 3, 6, 7, 8, 12 };  // One-to-one correspondence with existing texture files
    int styleType = availableStyles[styleSeed % 8];              // Cover all styles in array
    plot.appearance.styleType = styleType;

    // Set different appearance colors and features based on style type
    setBuildingAppearance(plot.appearance, styleType, plot.height);

    // Generate building outline
    if (plot.buildingType == 0) {
        // Rectangular building
        float sizeX = distX * 0.6f;
        float sizeZ = distZ * 0.6f;
        plot.outline.push_back(VoronoiPoint(plot.centerX - sizeX * 0.5f, plot.centerZ - sizeZ * 0.5f));
        plot.outline.push_back(VoronoiPoint(plot.centerX + sizeX * 0.5f, plot.centerZ - sizeZ * 0.5f));
        plot.outline.push_back(VoronoiPoint(plot.centerX + sizeX * 0.5f, plot.centerZ + sizeZ * 0.5f));
        plot.outline.push_back(VoronoiPoint(plot.centerX - sizeX * 0.5f, plot.centerZ + sizeZ * 0.5f));
    }
    else {
        // Polygon building (6-12 sides)
        int numFaces = randomInt(6, 12);
        for (int i = 0; i < numFaces; i++) {
            float angle = 2.0f * PI * i / numFaces;
            float radius = plot.baseRadius * (0.8f + randomFloat(0, 0.4f));
            plot.outline.push_back(VoronoiPoint(
                plot.centerX + radius * cos(angle),
                plot.centerZ + radius * sin(angle)
            ));
        }
    }

    return plot;
}

// Initialize NewVegas style city
void initVoronoiCity() {
    if (cityInitialized) return;

    srand(static_cast<unsigned int>(time(0)));
    buildingPlots.clear();
    trees.clear();
    grassPatches.clear();

    // Generate random streets
    generateRandomStreetsCoordinates();

    // Generate buildings or grass in areas between streets
    for (size_t i = 0; i < streetsOnX.size() - 1; i++) {
        float x1 = streetsOnX[i];
        float x2 = streetsOnX[i + 1];
        for (size_t j = 0; j < streetsOnZ.size() - 1; j++) {
            float z1 = streetsOnZ[j];
            float z2 = streetsOnZ[j + 1];

            // Decide to generate building or grass based on density
            if (randomFloat(0, 1) < BUILDING_DENSITY) {
                BuildingPlot plot = generateBuildingBetweenCoord(
                    x1 + PLOT_INSET, x2 - PLOT_INSET,
                    z1 + PLOT_INSET, z2 - PLOT_INSET
                );
                if (plot.outline.size() > 0) {
                    buildingPlots.push_back(plot);
                }
            }
            else {
                // Generate grass
                grassPatches.push_back(GrassPatch(x1 + PLOT_INSET, x2 - PLOT_INSET, z1 + PLOT_INSET, z2 - PLOT_INSET));
            }
        }
    }

    // Process boundary areas
    if (streetsOnX.size() > 0 && streetsOnX[0] > -CITY_SIZE * 0.4f) {
        for (size_t j = 0; j < streetsOnZ.size() - 1; j++) {
            float z1 = streetsOnZ[j];
            float z2 = streetsOnZ[j + 1];
            if (randomFloat(0, 1) < BUILDING_DENSITY) {
                BuildingPlot plot = generateBuildingBetweenCoord(
                    -CITY_SIZE * 0.4f, streetsOnX[0] - PLOT_INSET,
                    z1 + PLOT_INSET, z2 - PLOT_INSET
                );
                if (plot.outline.size() > 0) {
                    buildingPlots.push_back(plot);
                }
            }
        }
    }

    if (streetsOnX.size() > 0 && streetsOnX.back() < CITY_SIZE * 0.4f) {
        for (size_t j = 0; j < streetsOnZ.size() - 1; j++) {
            float z1 = streetsOnZ[j];
            float z2 = streetsOnZ[j + 1];
            if (randomFloat(0, 1) < BUILDING_DENSITY) {
                BuildingPlot plot = generateBuildingBetweenCoord(
                    streetsOnX.back() + PLOT_INSET, CITY_SIZE * 0.4f,
                    z1 + PLOT_INSET, z2 - PLOT_INSET
                );
                if (plot.outline.size() > 0) {
                    buildingPlots.push_back(plot);
                }
            }
        }
    }

    // Generate boundary trees (distant outline)
    int numTrees = randomInt(20, 40);
    for (int i = 0; i < numTrees; i++) {
        float randX = randomFloat(-CITY_SIZE * 0.45f, CITY_SIZE * 0.45f);
        float randZ = randomFloat(-CITY_SIZE * 0.45f, CITY_SIZE * 0.45f);
        float scale = randomFloat(0.25f, 0.55f);
        trees.push_back(Tree(randX, randZ, scale));
    }

    // Add clustered trees inside each grass patch, decorate empty areas
    for (const auto& grass : grassPatches) {
        int clusterTrees = randomInt(3, 7);
        for (int k = 0; k < clusterTrees; ++k) {
            float rx = randomFloat(grass.x1 + 0.4f, grass.x2 - 0.4f);
            float rz = randomFloat(grass.z1 + 0.4f, grass.z2 - 0.4f);
            float scale = randomFloat(0.35f, 0.8f);
            trees.push_back(Tree(rx, rz, scale));
        }
    }

    cityInitialized = true;
}

// Draw flat terrain (NewVegas style)
void drawFlatTerrain() {
    glPushMatrix();
    glColor3f(0.25f, 0.3f, 0.25f);  // Dark green ground
    glTranslatef(0, -2.0f, 0);
    glBegin(GL_QUADS);
    glNormal3f(0, 1, 0);
    glVertex3f(-CITY_SIZE * 0.6f, 0, -CITY_SIZE * 0.6f);
    glVertex3f(CITY_SIZE * 0.6f, 0, -CITY_SIZE * 0.6f);
    glVertex3f(CITY_SIZE * 0.6f, 0, CITY_SIZE * 0.6f);
    glVertex3f(-CITY_SIZE * 0.6f, 0, CITY_SIZE * 0.6f);
    glEnd();
    glPopMatrix();
}

// Draw night sky dome (using sky.bmp texture)
void drawSkyDome() {
    const float R = CITY_SIZE * 1.5f;   // Dome radius, slightly larger than city size
    const int stacks = 18;
    const int slices = 36;

    glPushMatrix();
    // Let ground roughly fall at hemisphere bottom
    glTranslatef(0.0f, -4.0f, 0.0f);

    glDisable(GL_LIGHTING);

    if (texturesLoaded && skyTexture != 0) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, skyTexture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
        glColor3f(1.0f, 1.0f, 1.0f);
    }
    else {
        glDisable(GL_TEXTURE_2D);
        glColor3f(0.02f, 0.02f, 0.05f);
    }

    // Only draw upper hemisphere, normals facing inward (lighting off has little effect here)
    for (int i = 0; i < stacks; ++i) {
        float t1 = (float)i / stacks;
        float t2 = (float)(i + 1) / stacks;
        float phi1 = t1 * (PI / 2.0f);
        float phi2 = t2 * (PI / 2.0f);
        float y1 = R * sinf(phi1);
        float y2 = R * sinf(phi2);
        float r1 = R * cosf(phi1);
        float r2 = R * cosf(phi2);

        glBegin(GL_TRIANGLE_STRIP);
        for (int j = 0; j <= slices; ++j) {
            float theta = (float)j / slices * 2.0f * PI;
            float x1 = r1 * cosf(theta);
            float z1 = r1 * sinf(theta);
            float x2 = r2 * cosf(theta);
            float z2 = r2 * sinf(theta);

            // Simple texture mapping based on spherical coordinates
            float u1 = 0.5f + atan2f(z1, x1) / (2.0f * PI);
            float v1 = 1.0f - (y1 / R);
            float u2 = 0.5f + atan2f(z2, x2) / (2.0f * PI);
            float v2 = 1.0f - (y2 / R);

            if (texturesLoaded && skyTexture != 0) {
                glTexCoord2f(u2, v2);
            }
            glVertex3f(x2, y2, z2);

            if (texturesLoaded && skyTexture != 0) {
                glTexCoord2f(u1, v1);
            }
            glVertex3f(x1, y1, z1);
        }
        glEnd();
    }

    glDisable(GL_TEXTURE_2D);
    glEnable(GL_LIGHTING);
    glPopMatrix();
}

// Draw random streets (NewVegas style, with markings and curb decoration)
void drawVoronoiRoads() {
    // Road body: slightly blue dark gray, simulates asphalt
    glColor3f(0.10f, 0.12f, 0.18f);

    // Draw streets in X direction
    for (auto x : streetsOnX) {
        glPushMatrix();
        glTranslatef(x, -1.95f, 0);
        glScalef(ROAD_WIDTH, 0.1f, CITY_SIZE);
        glutSolidCube(1.0f);
        glPopMatrix();

        // White solid lines on both sides of road (attached to road edge)
        glColor3f(0.9f, 0.9f, 0.9f);
        float edgeOffset = ROAD_WIDTH * 0.5f - 0.15f;
        glPushMatrix();
        glTranslatef(x + edgeOffset, -1.94f, 0);
        glScalef(0.1f, 0.11f, CITY_SIZE);
        glutSolidCube(1.0f);
        glPopMatrix();
        glPushMatrix();
        glTranslatef(x - edgeOffset, -1.94f, 0);
        glScalef(0.1f, 0.11f, CITY_SIZE);
        glutSolidCube(1.0f);
        glPopMatrix();

        // Draw road center line (yellow dashed effect)
        glColor3f(0.95f, 0.85f, 0.1f);  // Brighter yellow line
        float lineSpacing = 2.0f;
        for (float z = -CITY_SIZE * 0.4f; z < CITY_SIZE * 0.4f; z += lineSpacing * 2) {
            glPushMatrix();
            glTranslatef(x, -1.94f, z);
            glScalef(0.1f, 0.11f, lineSpacing * 0.8f);
            glutSolidCube(1.0f);
            glPopMatrix();
        }
        glColor3f(0.10f, 0.12f, 0.18f);  // Restore road color
    }

    // Draw streets in Z direction
    for (auto z : streetsOnZ) {
        glPushMatrix();
        glTranslatef(0, -1.95f, z);
        glScalef(CITY_SIZE, 0.1f, ROAD_WIDTH);
        glutSolidCube(1.0f);
        glPopMatrix();

        // White solid lines on both sides
        glColor3f(0.9f, 0.9f, 0.9f);
        float edgeOffset = ROAD_WIDTH * 0.5f - 0.15f;
        glPushMatrix();
        glTranslatef(0, -1.94f, z + edgeOffset);
        glScalef(CITY_SIZE, 0.11f, 0.1f);
        glutSolidCube(1.0f);
        glPopMatrix();
        glPushMatrix();
        glTranslatef(0, -1.94f, z - edgeOffset);
        glScalef(CITY_SIZE, 0.11f, 0.1f);
        glutSolidCube(1.0f);
        glPopMatrix();

        // Draw road center line (yellow dashed)
        glColor3f(0.95f, 0.85f, 0.1f);
        float lineSpacing = 2.0f;
        for (float x = -CITY_SIZE * 0.4f; x < CITY_SIZE * 0.4f; x += lineSpacing * 2) {
            glPushMatrix();
            glTranslatef(x, -1.94f, z);
            glScalef(lineSpacing * 0.8f, 0.11f, 0.1f);
            glutSolidCube(1.0f);
            glPopMatrix();
        }
        glColor3f(0.10f, 0.12f, 0.18f);  // Restore road color
    }

    // Draw street intersections (slightly elevated crossroad squares)
    glColor3f(0.16f, 0.16f, 0.20f);
    for (auto x : streetsOnX) {
        for (auto z : streetsOnZ) {
            glPushMatrix();
            glTranslatef(x, -1.94f, z);
            glScalef(ROAD_WIDTH, 0.12f, ROAD_WIDTH);
            glutSolidCube(1.0f);
            glPopMatrix();
        }
    }
}

// Draw grass
void drawGrassPatches() {
    for (const auto& grass : grassPatches) {
        // Base grass surface: slightly noisy rectangle
        glPushMatrix();
        float centerX = (grass.x1 + grass.x2) * 0.5f;
        float centerZ = (grass.z1 + grass.z2) * 0.5f;
        float sizeX = fabs(grass.x2 - grass.x1);
        float sizeZ = fabs(grass.z2 - grass.z1);
        glTranslatef(centerX, -1.99f, centerZ);
        glScalef(sizeX, 0.03f, sizeZ);
        glColor3f(0.15f, 0.35f, 0.15f);
        glutSolidCube(1.0f);
        glPopMatrix();

        // Overlay simple grass strips on grass, simulate thick grass
        int strips = 6;
        for (int i = 0; i < strips; ++i) {
            float localX = randomFloat(grass.x1 + 0.2f, grass.x2 - 0.2f);
            float localZ1 = grass.z1 + (i + 0.5f) * (sizeZ / strips) - 0.4f;
            float stripLen = sizeZ / (strips + 1);

            glPushMatrix();
            glTranslatef(localX, -1.97f, localZ1);
            glScalef(0.15f, 0.12f, stripLen);
            glColor3f(0.12f, 0.4f, 0.12f);
            glutSolidCube(1.0f);
            glPopMatrix();
        }
    }
}

// Draw trees
void drawTrees() {
    for (const auto& tree : trees) {
        glPushMatrix();
        glTranslatef(tree.x, -2.0f, tree.z);

        // Trunk (taller and thinner)
        glColor3f(0.38f, 0.23f, 0.14f);  // Brown
        glPushMatrix();
        glTranslatef(0, 1.0f * tree.scale, 0);
        glScalef(0.18f * tree.scale, 1.4f * tree.scale, 0.18f * tree.scale);
        glutSolidCube(1.0f);
        glPopMatrix();

        // Canopy: three-layer cone + top sphere, closer to reference
        glColor3f(0.1f, 0.45f, 0.18f);  // Dark green
        float baseY = 1.4f * tree.scale;
        for (int level = 0; level < 3; ++level) {
            float h = 0.9f * tree.scale;
            float r = 0.7f * tree.scale - level * 0.12f;
            glPushMatrix();
            glTranslatef(0, baseY + level * 0.5f * tree.scale, 0);
            glRotatef(-90, 1, 0, 0);
            glutSolidCone(r, h, 10, 1);
            glPopMatrix();
        }

        // Top sphere
        glPushMatrix();
        glTranslatef(0, baseY + 1.3f * tree.scale, 0);
        glutSolidSphere(0.25f * tree.scale, 10, 10);
        glPopMatrix();

        glPopMatrix();
    }
}

// 绘制建筑物（NewVegas 风格，带多种外观样式）
void drawExtrudedBuilding(const BuildingPlot& plot) {
    if (plot.outline.size() < 3) return;

    const BuildingAppearance& app = plot.appearance;
    float baseY = -2.0f;
    float topY = baseY + plot.height;

    int textureIndex = app.styleType;
    if (textureIndex < 0) textureIndex = 0;
    if (textureIndex > 12) textureIndex = 12;
    GLuint wallTex = buildingTextures[textureIndex];
    bool useTexture = (wallTex != 0 && texturesLoaded);

    auto taperedOutline = scaleOutline(plot.outline, plot.centerX, plot.centerZ,
        std::max(0.25f, 1.0f - plot.taperFactor));
    float texRepeatV = std::max(1.5f, plot.height / 3.0f);

    glPushMatrix();
    if (useTexture) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, wallTex);
        glColor3f(1.0f, 1.0f, 1.0f);
    }
    else {
        glDisable(GL_TEXTURE_2D);
        glColor3f(app.wallR, app.wallG, app.wallB);
    }

    for (size_t i = 0; i < plot.outline.size(); ++i) {
        size_t next = (i + 1) % plot.outline.size();
        float dx = plot.outline[next].x - plot.outline[i].x;
        float dz = plot.outline[next].z - plot.outline[i].z;
        float len = sqrt(dx * dx + dz * dz);
        if (len < 0.001f) continue;
        float nx = dz / len;
        float nz = -dx / len;

        glBegin(GL_QUADS);
        glNormal3f(nx, 0, nz);
        if (useTexture) glTexCoord2f(0.0f, texRepeatV);
        glVertex3f(plot.outline[i].x, baseY, plot.outline[i].z);
        if (useTexture) glTexCoord2f(1.0f, texRepeatV);
        glVertex3f(plot.outline[next].x, baseY, plot.outline[next].z);
        if (useTexture) glTexCoord2f(1.0f, 0.0f);
        glVertex3f(taperedOutline[next].x, topY, taperedOutline[next].z);
        if (useTexture) glTexCoord2f(0.0f, 0.0f);
        glVertex3f(taperedOutline[i].x, topY, taperedOutline[i].z);
        glEnd();
    }

    // Neon bands
    if (plot.hasNeonBands && plot.neonBandCount > 0) {
        glDisable(GL_TEXTURE_2D);
        glDisable(GL_LIGHTING);
        glColor3f(app.neonR, app.neonG, app.neonB);
        for (int band = 1; band <= plot.neonBandCount; ++band) {
            float t = band / static_cast<float>(plot.neonBandCount + 1);
            float bandY = baseY + plot.height * t;
            glBegin(GL_QUADS);
            for (size_t i = 0; i < plot.outline.size(); ++i) {
                size_t next = (i + 1) % plot.outline.size();
                glVertex3f(plot.outline[i].x, bandY + 0.02f, plot.outline[i].z);
                glVertex3f(plot.outline[next].x, bandY + 0.02f, plot.outline[next].z);
                glVertex3f(plot.outline[next].x, bandY - 0.02f, plot.outline[next].z);
                glVertex3f(plot.outline[i].x, bandY - 0.02f, plot.outline[i].z);
            }
            glEnd();
        }
        glEnable(GL_LIGHTING);
        if (useTexture) {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, wallTex);
        }
        else {
            glDisable(GL_TEXTURE_2D);
        }
    }

    // Add windows/vertical lines
    if (app.hasVerticalLines || app.hasWindows) {
        glDisable(GL_TEXTURE_2D);
        glColor3f(app.accentR * 0.8f, app.accentG * 0.8f, app.accentB * 0.8f);
        for (size_t i = 0; i < plot.outline.size(); ++i) {
            glBegin(GL_LINES);
            glVertex3f(plot.outline[i].x, baseY, plot.outline[i].z);
            glVertex3f(taperedOutline[i].x, topY, taperedOutline[i].z);
            glEnd();
        }
        if (useTexture) {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, wallTex);
        }
    }

    // Roof
    bool roofTex = (roofTexture != 0 && texturesLoaded);
    if (roofTex) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, roofTexture);
        glColor3f(1.0f, 1.0f, 1.0f);
    }
    else {
        glDisable(GL_TEXTURE_2D);
        glColor3f(app.roofR, app.roofG, app.roofB);
    }

    glBegin(GL_POLYGON);
    glNormal3f(0, 1, 0);
    for (size_t i = 0; i < taperedOutline.size(); ++i) {
        if (roofTex) {
            float relX = taperedOutline[i].x - plot.centerX;
            float relZ = taperedOutline[i].z - plot.centerZ;
            glTexCoord2f(0.5f + relX * 0.5f, 0.5f + relZ * 0.5f);
        }
        glVertex3f(taperedOutline[i].x, topY, taperedOutline[i].z);
    }
    glEnd();
    glDisable(GL_TEXTURE_2D);

    // Spire
    if (plot.hasSpire) {
        glColor3f(app.accentR * 0.9f, app.accentG * 0.9f, app.accentB * 0.9f);
        glPushMatrix();
        glTranslatef(plot.centerX, topY, plot.centerZ);
        glutSolidCylinder(0.2f, plot.height * 0.15f, 12, 1);
        glTranslatef(0, plot.height * 0.15f, 0);
        glColor3f(app.neonR, app.neonG, app.neonB);
        glutSolidCone(0.15f, plot.height * 0.2f, 10, 1);
        glPopMatrix();
    }

    // Billboard
    if (plot.hasBillboard) {
        glDisable(GL_LIGHTING);
        glColor3f(app.neonR, app.neonG, app.neonB);
        glPushMatrix();
        glTranslatef(plot.centerX, baseY + plot.height * 0.65f, plot.centerZ);
        glRotatef(plot.billboardDirection * 180.0f / PI, 0, 1, 0);
        glTranslatef(plot.baseRadius * 0.6f, 0, 0);
        glScalef(1.0f, 1.5f, 0.05f);
        glutSolidCube(1.0f);
        glPopMatrix();
        glEnable(GL_LIGHTING);
    }

    glPopMatrix();
}

// Draw all buildings
void drawAllBuildings() {
    for (const auto& plot : buildingPlots) {
        drawExtrudedBuilding(plot);
    }
}

// Draw boundary walls (NewVegas style)
void drawBoundaryWalls() {
    const float WALL_HEIGHT = 40.0f;   // Wall height increased, let entire image fill view
    const float WALL_THICKNESS = 1.0f;
    const float BOUNDARY = CITY_SIZE * 0.5f;

    float baseY = -2.0f;
    float topY = baseY + WALL_HEIGHT;

    // North wall (+Z) - entire surface uses dangiuz-134.bmp
    if (boundaryWallTextures[0] != 0 && texturesLoaded) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, boundaryWallTextures[0]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
        glColor3f(1.0f, 1.0f, 1.0f);
    }
    else {
        glDisable(GL_TEXTURE_2D);
        glColor3f(0.35f, 0.35f, 0.4f);
    }
    glBegin(GL_QUADS);
    glNormal3f(0, 0, -1);
    // Invert V coordinates to correct image orientation: bottom uses v=1, top uses v=0
    glTexCoord2f(0.0f, 1.0f); glVertex3f(-BOUNDARY, baseY, BOUNDARY);
    glTexCoord2f(1.0f, 1.0f); glVertex3f(BOUNDARY, baseY, BOUNDARY);
    glTexCoord2f(1.0f, 0.0f); glVertex3f(BOUNDARY, topY, BOUNDARY);
    glTexCoord2f(0.0f, 0.0f); glVertex3f(-BOUNDARY, topY, BOUNDARY);
    glEnd();

    // South wall (-Z) - entire surface uses dangiuz-139.bmp
    if (boundaryWallTextures[1] != 0 && texturesLoaded) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, boundaryWallTextures[1]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
        glColor3f(1.0f, 1.0f, 1.0f);
    }
    else {
        glDisable(GL_TEXTURE_2D);
        glColor3f(0.35f, 0.35f, 0.4f);
    }
    glBegin(GL_QUADS);
    glNormal3f(0, 0, 1);
    glTexCoord2f(0.0f, 1.0f); glVertex3f(BOUNDARY, baseY, -BOUNDARY);
    glTexCoord2f(1.0f, 1.0f); glVertex3f(-BOUNDARY, baseY, -BOUNDARY);
    glTexCoord2f(1.0f, 0.0f); glVertex3f(-BOUNDARY, topY, -BOUNDARY);
    glTexCoord2f(0.0f, 0.0f); glVertex3f(BOUNDARY, topY, -BOUNDARY);
    glEnd();

    // East wall (+X) - entire surface uses dangiuz-150.bmp
    if (boundaryWallTextures[2] != 0 && texturesLoaded) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, boundaryWallTextures[2]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
        glColor3f(1.0f, 1.0f, 1.0f);
    }
    else {
        glDisable(GL_TEXTURE_2D);
        glColor3f(0.35f, 0.35f, 0.4f);
    }
    glBegin(GL_QUADS);
    glNormal3f(-1, 0, 0);
    glTexCoord2f(0.0f, 1.0f); glVertex3f(BOUNDARY, baseY, BOUNDARY);
    glTexCoord2f(1.0f, 1.0f); glVertex3f(BOUNDARY, baseY, -BOUNDARY);
    glTexCoord2f(1.0f, 0.0f); glVertex3f(BOUNDARY, topY, -BOUNDARY);
    glTexCoord2f(0.0f, 0.0f); glVertex3f(BOUNDARY, topY, BOUNDARY);
    glEnd();

    // West wall (-X) - entire surface uses dangiuz-166.bmp
    if (boundaryWallTextures[3] != 0 && texturesLoaded) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, boundaryWallTextures[3]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
        glColor3f(1.0f, 1.0f, 1.0f);
    }
    else {
        glDisable(GL_TEXTURE_2D);
        glColor3f(0.35f, 0.35f, 0.4f);
    }
    glBegin(GL_QUADS);
    glNormal3f(1, 0, 0);
    glTexCoord2f(0.0f, 1.0f); glVertex3f(-BOUNDARY, baseY, -BOUNDARY);
    glTexCoord2f(1.0f, 1.0f); glVertex3f(-BOUNDARY, baseY, BOUNDARY);
    glTexCoord2f(1.0f, 0.0f); glVertex3f(-BOUNDARY, topY, BOUNDARY);
    glTexCoord2f(0.0f, 0.0f); glVertex3f(-BOUNDARY, topY, -BOUNDARY);
    glEnd();

    glDisable(GL_TEXTURE_2D);
}

// Draw street details (signs)
void drawStreetDetails() {
    // Add signs at street intersections
    for (auto x : streetsOnX) {
        for (auto z : streetsOnZ) {
            // Sign post
            glColor3f(0.4f, 0.4f, 0.45f);  // Silver
            glPushMatrix();
            glTranslatef(x + ROAD_WIDTH * 0.3f, -2.0f, z + ROAD_WIDTH * 0.3f);
            glScalef(0.05f, 1.5f, 0.05f);
            glutSolidCube(1.0f);
            glPopMatrix();

            // Sign board (small square)
            glColor3f(0.9f, 0.9f, 0.1f);  // Yellow
            glPushMatrix();
            glTranslatef(x + ROAD_WIDTH * 0.3f, -0.8f, z + ROAD_WIDTH * 0.3f);
            glScalef(0.3f, 0.2f, 0.05f);
            glutSolidCube(1.0f);
            glPopMatrix();
        }
    }
}

// Draw entire city (NewVegas style)
void drawCity() {
    if (!cityInitialized) {
        initVoronoiCity();
    }

    // Draw sky dome first
    drawSkyDome();

    drawFlatTerrain();
    drawGrassPatches();
    drawVoronoiRoads();
    drawStreetDetails();
    drawAllBuildings();
    drawTrees();
    drawBoundaryWalls();
}

void renderBitmapString(float x, float y, const char* text) {
    glRasterPos2f(x, y);
    while (*text) {
        glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, *text++);
    }
}

void drawHelpOverlay() {
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, windowWidth, 0, windowHeight);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_DEPTH_TEST);

    glColor3f(0.0f, 0.9f, 1.0f); // #00E5FF
    const char* instructions[] = {
        "Help Info",
        "Use WASD to move",
        "V to switch viewing",
        "IO or mouse wheel to zoom in/out",
        "Drag to rotate the camera direction"
    };

    float y = windowHeight - 25.0f;
    for (const char* line : instructions) {
        renderBitmapString(15.0f, y, line);
        y -= 22.0f;
    }

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glEnable(GL_TEXTURE_2D);

    glPopMatrix(); // Modelview
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

void mouseButton(int button, int state, int x, int y) {
    if (button == GLUT_LEFT_BUTTON) {
        mouseLeftDown = (state == GLUT_DOWN);
        lastMouseX = x;
        lastMouseY = y;
    }
    // freeglut: 3 = wheel up, 4 = wheel down
    if (state == GLUT_DOWN) {
        if (button == 3) {
            if (firstPerson) {
                fpDistance -= 0.2f;
                if (fpDistance < FP_MIN_DIST) fpDistance = FP_MIN_DIST;
            }
            else {
                cameraDistance -= 1.0f;
                if (cameraDistance < 10.0f) cameraDistance = 10.0f;
            }
        }
        else if (button == 4) {
            if (firstPerson) {
                fpDistance += 0.2f;
                if (fpDistance > FP_MAX_DIST) fpDistance = FP_MAX_DIST;
            }
            else {
                cameraDistance += 1.0f;
                if (cameraDistance > 150.0f) cameraDistance = 150.0f;
            }
        }
    }
}

void mouseMotion(int x, int y) {
    if (mouseLeftDown) {
        if (firstPerson) {
            fpYaw += (x - lastMouseX) * 0.005f;
            fpPitch = 0.0f; // Lock pitch angle, maintain horizontal view
        }
        else {
            cameraYaw += (x - lastMouseX) * 0.005f;
            cameraPitch += (y - lastMouseY) * 0.005f;
            if (cameraPitch > 1.5f) cameraPitch = 1.5f;
            if (cameraPitch < -1.5f) cameraPitch = -1.5f;
        }
        lastMouseX = x;
        lastMouseY = y;
        glutPostRedisplay();
    }
}


void displayObject() {
    float camX, camY, camZ;

    if (firstPerson) {
        // First-person: horizontal view, allows yaw rotation
        const float headHeight = 3.0f;
        float headX = robotX;
        float headY = headHeight;
        float headZ = robotZ;

        float viewAngle = robotAngle + fpYaw;
        float forwardX = sin(viewAngle);
        float forwardY = 0.0f;
        float forwardZ = -cos(viewAngle);

        camX = headX - forwardX * fpDistance;
        camY = headY;  // 保持水平高度
        camZ = headZ - forwardZ * fpDistance;

        float targetX = headX + forwardX;
        float targetY = headY;
        float targetZ = headZ + forwardZ;
        gluLookAt(camX, camY, camZ, targetX, targetY, targetZ, 0, 1, 0);
    }
    else {
        // Third-person: orbital camera, supports zoom
        float r = cameraDistance;
        camX = robotX + r * cos(cameraPitch) * sin(cameraYaw);
        camY = 2.0f + r * sin(cameraPitch);
        camZ = robotZ + r * cos(cameraPitch) * cos(cameraYaw);
        gluLookAt(camX, camY, camZ, robotX, 2, robotZ, 0, 1, 0);
    }
}

void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glLoadIdentity();

    displayObject();  // Call displayObject() to set camera

    // Draw procedurally generated city (flat terrain + Voronoi grid roads + building extrusion)
    drawCity();

    // 保留原有元素
    drawRobotScene();
    drawDrone();
    drawTrain();
    drawHelpOverlay();

    glutSwapBuffers();
}


int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(800, 600);
    glutCreateWindow("Cyber City Skyline");

    glEnable(GL_NORMALIZE);
    glEnable(GL_TEXTURE_2D);  // Enable texture
    initLighting();
    initBuildingTextures();  // Initialize building textures
    glutReshapeFunc(reshape);

    glutKeyboardFunc(keyboard);
    glutMouseFunc(mouseButton);
    glutMotionFunc(mouseMotion);

    glEnable(GL_DEPTH_TEST);
    glutDisplayFunc(display);
    glutTimerFunc(16, update, 0);
    glutMainLoop();
    return 0;
}