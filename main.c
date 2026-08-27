/*
 * ============================================================
 *  ATOM EXPLORER — Interactive Periodic Table & 3D Atom Viewer
 * ============================================================
 *  TEAM MEMBERS & WORKLOAD DISTRIBUTION:
 *
 *  Member 1 — Primitive Drawing & Polygon Fill
 *             Owns: All shape utility functions, periodic table
 *             grid drawing, cell color filling, legend
 *
 *  Member 2 — 2D Transformations & Clipping
 *             Owns: Mouse-to-GL coordinate mapping, screen
 *             switching, scissor clipping on info panel,
 *             hover detection, keyboard/mouse callbacks
 *
 *  Member 3 — 3D Transformations & Projection 
 *             Owns: Camera setup (gluLookAt, gluPerspective),
 *             atom rotation via glRotatef, shell tilt angles,
 *             3D coordinate system management
 *
 *  Member 4 — Visible Surface Detection 
 *             Owns: Z-buffer depth testing, nucleus sphere
 *             packing with correct depth ordering,
 *             glutSolidSphere overlap resolution
 *
 *  Member 5 — Animation & Double Buffering 
 *             Owns: Timer loop (~60fps), electron orbit
 *             animation, auto-spin, speed control,
 *             GLUT_DOUBLE buffering setup
 *
 * ============================================================
 *  HOW TO COMPILE:
 *    gcc main.c -o main -lfreeglut -lopengl32 -lglu32 -lm
 *  HOW TO RUN:
 *    main.exe
 * ============================================================
 *  CONTROLS (Atom View Screen):
 *    Left Mouse Drag    — Rotate atom freely (full 360)
 *    Scroll Up/Down     — Zoom in / Zoom out
 *    A                  — Toggle auto-spin on/off
 *    P                  — Pause/resume electron animation
 *    + / -              — Speed up / slow down electrons
 *    Left/Right Arrow   — Browse previous/next element
 *    Up/Down Arrow      — Scroll the info panel
 *    B                  — Go back to periodic table
 * ============================================================
 */

#include <GL/glut.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

/* ============================================================
   CONSTANTS
   ============================================================ */
#define WINDOW_WIDTH  1100
#define WINDOW_HEIGHT 650
#define PI            3.14159265358979323846f
#define MAX_SHELLS    4
#define MAX_ELEMENTS  20
#define NUM_STARS     200

/* ============================================================
   DYNAMIC WINDOW SIZE
   ============================================================ */
int winW = 1100;
int winH = 650;

/* ============================================================
   SCREEN STATE
   0 = Periodic Table   1 = Atom View
   ============================================================ */
int currentScreen   = 0;
int selectedElement = 0;
int hoveredElement  = -1;

/* ============================================================
   3D ROTATION & ZOOM  (Member 3)
   rotX/rotY controlled by mouse drag → glRotatef in drawAtomView
   zoomLevel controls gluLookAt camera distance
   ============================================================ */
float rotX       = 20.0f;
float rotY       = 0.0f;
int   mouseDown  = 0;
int   lastMouseX = 0;
int   lastMouseY = 0;
float zoomLevel  = 1.0f;
#define ZOOM_MIN 0.3f
#define ZOOM_MAX 3.5f

/* ============================================================
   ANIMATION STATE  (Member 5)
   animAngle    — increases each timer tick to orbit electrons
   autoSpin     — slowly rotates whole atom on Y axis
   pauseAnim    — freezes electron positions
   electronSpeed — multiplier for orbit speed
   ============================================================ */
float animAngle     = 0.0f;
int   autoSpin      = 1;
int   pauseAnim     = 0;
float electronSpeed = 1.0f;

/* ============================================================
   INFO PANEL SCROLL  (Member 2 — clipping & 2D transform)
   panelScroll shifts panel content up/down
   Scissor test clips content to panel bounds
   ============================================================ */
float panelScroll = 0.0f;
#define PANEL_SCROLL_STEP 0.08f
#define PANEL_SCROLL_MAX  1.20f

/* ============================================================
   STARS
   ============================================================ */
float starX[NUM_STARS], starY[NUM_STARS], starB[NUM_STARS];

/* ============================================================
   ELEMENT DATA STRUCTURE
   ============================================================ */
typedef struct {
    int   atomicNumber;
    char  symbol[4];
    char  name[20];
    float atomicMass;
    int   protons;
    int   neutrons;
    int   shells;
    int   shellConfig[MAX_SHELLS];
    char  category[25];
    float colorR, colorG, colorB;
    int   row, col;
} Element;

/*
 * Compact 8-column layout — no transition metal gap
 * Col 1-2 = Groups 1-2 | Col 3-8 = Groups 13-18
 * Elements 19-20 (K, Ca) in row 4
 */
Element elements[MAX_ELEMENTS] = {
    { 1,"H",  "Hydrogen",   1.008f,  1,  0,1,{1,0,0,0},"Nonmetal",        0.5f,0.9f,0.5f,1,1},
    { 2,"He", "Helium",     4.003f,  2,  2,1,{2,0,0,0},"Noble Gas",        0.6f,0.3f,0.8f,1,8},
    { 3,"Li", "Lithium",    6.941f,  3,  4,2,{2,1,0,0},"Alkali Metal",     0.9f,0.3f,0.3f,2,1},
    { 4,"Be", "Beryllium",  9.012f,  4,  5,2,{2,2,0,0},"Alkaline Earth",   0.9f,0.6f,0.2f,2,2},
    { 5,"B",  "Boron",     10.811f,  5,  6,2,{2,3,0,0},"Metalloid",        0.2f,0.7f,0.6f,2,3},
    { 6,"C",  "Carbon",    12.011f,  6,  6,2,{2,4,0,0},"Nonmetal",         0.5f,0.9f,0.5f,2,4},
    { 7,"N",  "Nitrogen",  14.007f,  7,  7,2,{2,5,0,0},"Nonmetal",         0.5f,0.9f,0.5f,2,5},
    { 8,"O",  "Oxygen",    15.999f,  8,  8,2,{2,6,0,0},"Nonmetal",         0.5f,0.9f,0.5f,2,6},
    { 9,"F",  "Fluorine",  18.998f,  9, 10,2,{2,7,0,0},"Halogen",          0.9f,0.4f,0.6f,2,7},
    {10,"Ne", "Neon",      20.180f, 10, 10,2,{2,8,0,0},"Noble Gas",        0.6f,0.3f,0.8f,2,8},
    {11,"Na", "Sodium",    22.990f, 11, 12,3,{2,8,1,0},"Alkali Metal",     0.9f,0.3f,0.3f,3,1},
    {12,"Mg", "Magnesium", 24.305f, 12, 12,3,{2,8,2,0},"Alkaline Earth",   0.9f,0.6f,0.2f,3,2},
    {13,"Al", "Aluminium", 26.982f, 13, 14,3,{2,8,3,0},"Post-Trans Metal", 0.5f,0.6f,0.8f,3,3},
    {14,"Si", "Silicon",   28.086f, 14, 14,3,{2,8,4,0},"Metalloid",        0.2f,0.7f,0.6f,3,4},
    {15,"P",  "Phosphorus",30.974f, 15, 16,3,{2,8,5,0},"Nonmetal",         0.5f,0.9f,0.5f,3,5},
    {16,"S",  "Sulfur",    32.065f, 16, 16,3,{2,8,6,0},"Nonmetal",         0.5f,0.9f,0.5f,3,6},
    {17,"Cl", "Chlorine",  35.453f, 17, 18,3,{2,8,7,0},"Halogen",          0.9f,0.4f,0.6f,3,7},
    {18,"Ar", "Argon",     39.948f, 18, 22,3,{2,8,8,0},"Noble Gas",        0.6f,0.3f,0.8f,3,8},
    {19,"K",  "Potassium", 39.098f, 19, 20,4,{2,8,8,1},"Alkali Metal",     0.9f,0.3f,0.3f,4,1},
    {20,"Ca", "Calcium",   40.078f, 20, 20,4,{2,8,8,2},"Alkaline Earth",   0.9f,0.6f,0.2f,4,2},
};

/*
|||||||||||||||||||||||||||||||||||||||||||||||||||||||||||||||
   MEMBER 1-Primitive Drawing & Polygon Fill

   CONCEPTS USED:
   - Point, line, and polygon primitives (GL_QUADS, GL_LINE_LOOP,
     GL_POINTS, GL_TRIANGLE_FAN)
   - Circle drawing using trigonometric parametric equations
     x = cx + r*cos(angle),  y = cy + r*sin(angle)
   - Line drawing using GL_LINES

   - Polygon fill using GL_QUADS (scan-line fill equivalent)
   - GL_TRIANGLE_FAN for filled circle (fan triangulation)
   - Color filling — glColor3f sets fill color before each shape
   ============================================================ */

/* Draw bitmap text at a 2D GL coordinate position */
void drawText2D(float x, float y, char *text, void *font) {
    glRasterPos2f(x, y);
    while (*text) glutBitmapCharacter(font, *text++);
}

/*
 * Polygon Fill
 * Draws a filled rectangle using GL_QUADS (4-vertex polygon)
 * OpenGL fills it using its internal scan-line fill algorithm
 */
void drawRect2D(float x, float y, float w, float h) {
    glBegin(GL_QUADS);                  /* 4-sided polygon */
        glVertex2f(x,     y);           /* bottom-left  */
        glVertex2f(x + w, y);           /* bottom-right */
        glVertex2f(x + w, y + h);       /* top-right    */
        glVertex2f(x,     y + h);       /* top-left     */
    glEnd();
}

/*
 * Line Drawing
 * Draws rectangle outline using GL_LINE_LOOP (connected lines)
 */
void drawRectOutline2D(float x, float y, float w, float h) {
    glBegin(GL_LINE_LOOP);
        glVertex2f(x,     y);
        glVertex2f(x + w, y);
        glVertex2f(x + w, y + h);
        glVertex2f(x,     y + h);
    glEnd();
}

/*
 * Circle Drawing + Fill
 * Uses parametric equation: x = cx + r*cos(a), y = cy + r*sin(a)
 * GL_TRIANGLE_FAN creates a filled circle from a center point
 * with triangles fanning out to each point on the circumference
 */
void drawFilledCircle2D(float cx, float cy, float r, int seg) {
    glBegin(GL_TRIANGLE_FAN);
        glVertex2f(cx, cy);             /* center — fan origin */
        for (int i = 0; i <= seg; i++) {
            float a = 2.0f * PI * i / seg;
            /* Parametric circle equation*/
            glVertex2f(cx + r * cosf(a), cy + r * sinf(a));
        }
    glEnd();
}

/* ============================================================
   MEMBER 1 — Star Background Init
   Points placed using modulo pattern across screen
   GL_POINTS primitive
   ============================================================ */
void initStars() {
    for (int i = 0; i < NUM_STARS; i++) {
        starX[i] = (float)((i * 137 + 50) % 1920);
        starY[i] = (float)((i * 97  + 30) % 1080);
        starB[i] = 0.3f + (float)(i % 7) / 10.0f;
    }
}

/* Draw star background using GL_POINTS primitive */
void drawStarBackground() {
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    gluOrtho2D(-1.0, 1.0, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);  glPushMatrix(); glLoadIdentity();

    /*filled rectangle for background */
    glColor3f(0.02f, 0.02f, 0.08f);
    drawRect2D(-1.0f, -1.0f, 2.0f, 2.0f);

    /*GL_POINTS for stars */
    glPointSize(2.0f);
    glBegin(GL_POINTS);
    for (int i = 0; i < NUM_STARS; i++) {
        glColor3f(starB[i], starB[i], starB[i]);
        glVertex2f((starX[i] / 1920.0f) * 2.0f - 1.0f,
                   (starY[i] / 1080.0f) * 2.0f - 1.0f);
    }
    glEnd();
    glPointSize(1.0f);

    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW);  glPopMatrix();
}

/* ============================================================
   MEMBER 1 — Periodic Table Screen 
   Uses:
   - GL_QUADS for filled cells           (polygon fill)
   - GL_LINE_LOOP for cell borders       (line drawing)
   - GL_TRIANGLE_FAN for legend dots     (circle)
   - Color fill per category             (color fill)
   ============================================================ */
void drawPeriodicTable() {
    /*fill background with solid color */
    glColor3f(0.08f, 0.08f, 0.12f);
    drawRect2D(-1.0f, -1.0f, 2.0f, 2.0f);

    glColor3f(1.0f, 1.0f, 1.0f);
    drawText2D(-0.18f, 0.88f, "PERIODIC TABLE EXPLORER",
               GLUT_BITMAP_HELVETICA_18);
    drawText2D(-0.30f, 0.80f,
               "Click any element to explore its 3D atomic structure",
               GLUT_BITMAP_HELVETICA_12);

    /* Cell dimensions for 8-column compact layout */
    float cellW  = 0.215f;
    float cellH  = 0.165f;
    float padX   = 0.008f;
    float padY   = 0.012f;
    float startX = -0.95f;
    float startY =  0.68f;

    for (int i = 0; i < MAX_ELEMENTS; i++) {
        Element *e = &elements[i];
        float x = startX + (e->col - 1) * (cellW + padX);
        float y = startY - (e->row - 1) * (cellH + padY);

        /* hover glow: Member 2 sets hoveredElement,
           Member 1 renders the white highlight border here */
        if (i == hoveredElement) {
            glColor3f(1.0f, 1.0f, 1.0f);
            drawRect2D(x - 0.006f, y - cellH - 0.006f,
                       cellW + 0.012f, cellH + 0.012f);
        }

        /*Polygon fill: fill cell with category color */
        glColor3f(e->colorR * 0.65f, e->colorG * 0.65f, e->colorB * 0.65f);
        drawRect2D(x, y - cellH, cellW, cellH);

        /*Line drawing: draw cell border outline */
        glColor3f(e->colorR, e->colorG, e->colorB);
        drawRectOutline2D(x, y - cellH, cellW, cellH);

        /* Text labels inside cell */
        char num[5]; sprintf(num, "%d", e->atomicNumber);
        glColor3f(0.9f, 0.9f, 0.9f);
        drawText2D(x + 0.008f, y - 0.030f, num, GLUT_BITMAP_HELVETICA_10);

        glColor3f(1.0f, 1.0f, 1.0f);
        float symOff = (strlen(e->symbol) == 1) ? 0.075f : 0.048f;
        drawText2D(x + symOff, y - 0.085f, e->symbol, GLUT_BITMAP_HELVETICA_18);

        glColor3f(0.85f, 0.85f, 0.85f);
        char shortName[12]; strncpy(shortName, e->name, 11); shortName[11] = '\0';
        drawText2D(x + 0.005f, y - cellH + 0.012f, shortName,
                   GLUT_BITMAP_HELVETICA_10);
    }

    /* Color legend using filled rectangles and circles */
    float lx = -0.95f, ly2 = -0.72f;
    glColor3f(1.0f, 1.0f, 1.0f);
    drawText2D(lx, ly2 + 0.06f, "LEGEND:", GLUT_BITMAP_HELVETICA_12);

    struct { char *n; float r, g, b; } cats[] = {
        {"Nonmetal",     0.5f,0.9f,0.5f},
        {"Noble Gas",    0.6f,0.3f,0.8f},
        {"Alkali Metal", 0.9f,0.3f,0.3f},
        {"Alk. Earth",   0.9f,0.6f,0.2f},
        {"Metalloid",    0.2f,0.7f,0.6f},
        {"Halogen",      0.9f,0.4f,0.6f},
        {"Post-Trans",   0.5f,0.6f,0.8f},
    };
    for (int i = 0; i < 7; i++) {
        float cx = lx + i * 0.28f;
        /* filled color swatch box */
        glColor3f(cats[i].r * 0.7f, cats[i].g * 0.7f, cats[i].b * 0.7f);
        drawRect2D(cx, ly2 - 0.04f, 0.018f, 0.04f);
        glColor3f(0.9f, 0.9f, 0.9f);
        drawText2D(cx + 0.025f, ly2 - 0.025f, cats[i].n,
                   GLUT_BITMAP_HELVETICA_10);
    }

    glColor3f(0.5f, 0.5f, 0.5f);
    drawText2D(-0.22f, -0.92f,
               "Hover to highlight  |  Click to view 3D atomic structure",
               GLUT_BITMAP_HELVETICA_12);
}

/*
||||||||||||||||||||||||||||||||||||||||||||||||||||||
   MEMBER 2 — 2D Transformations & Clipping

   CONCEPTS USED:
   - 2D coordinate transformation: converting mouse pixel
     coordinates into OpenGL world coordinates
     Formula: glX = (mouseX / winW) * 2.0 - 1.0
              glY = 1.0 - (mouseY / winH) * 2.0
   - Scissor clipping: restricts rendering to a rectangular
     region (the info panel), equivalent to window clipping— glScissor(x, y, width, height)
   - Translation via gluOrtho2D sets the 2D viewing transform
   ============================================================ */

/*
 * Scissor Clipping
 * Scrollable info panel — content is clipped to panel bounds
 * using OpenGL scissor test (equivalent to viewport clipping)
 */
void drawInfoPanel() {
    Element *e = &elements[selectedElement];

    /* Switch to 2D orthographic for overlay */
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    gluOrtho2D(-1.0, 1.0, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);  glPushMatrix(); glLoadIdentity();
    glDisable(GL_DEPTH_TEST);

    /* Panel bounds in GL coordinates */
    float px = 0.52f, py = -0.95f;
    float pw = 0.46f, ph = 1.90f;

    /* Panel background and border */
    glColor3f(0.03f, 0.03f, 0.12f);
    drawRect2D(px, py, pw, ph);
    glColor3f(0.25f, 0.25f, 0.55f);
    drawRectOutline2D(px, py, pw, ph);

    /*
     * Scissor Clipping (Window Clipping)
     * Convert GL panel bounds → pixel coordinates for glScissor
     * This clips all drawing to inside the panel rectangle
     * equivalent to Cohen-Sutherland window clipping
     */
    int sx = (int)((px + 1.0f) / 2.0f * winW) + 2;
    int sy = (int)((py + 1.0f) / 2.0f * winH) + 2;
    int sw = (int)(pw / 2.0f * winW) - 4;
    int sh = (int)(ph / 2.0f * winH) - 4;
    glEnable(GL_SCISSOR_TEST);  /* Enable clipping region */
    glScissor(sx, sy, sw, sh);  /* Define clip rectangle */

    /* panelScroll shifts content upward — a 2D translation */
    float scroll = panelScroll;
    float ly = py + ph - 0.12f + scroll;
    float lg = 0.095f;

    /* Element symbol */
    glColor3f(e->colorR, e->colorG, e->colorB);
    drawText2D(px + 0.13f, ly, e->symbol, GLUT_BITMAP_TIMES_ROMAN_24);
    ly -= 0.10f;

    glColor3f(0.3f, 0.3f, 0.55f);
    glBegin(GL_LINES);
    glVertex2f(px + 0.02f, ly); glVertex2f(px + pw - 0.02f, ly);
    glEnd();
    ly -= 0.06f;

    /* Element info section */
    glColor3f(0.7f, 0.7f, 1.0f);
    drawText2D(px + 0.03f, ly, "ELEMENT INFO", GLUT_BITMAP_HELVETICA_12);
    ly -= lg;

    char line[60];
    glColor3f(1.0f, 1.0f, 1.0f);
    sprintf(line, "Name     : %s", e->name);
    drawText2D(px + 0.03f, ly, line, GLUT_BITMAP_HELVETICA_12); ly -= lg;

    glColor3f(e->colorR, e->colorG, e->colorB);
    sprintf(line, "Category : %s", e->category);
    drawText2D(px + 0.03f, ly, line, GLUT_BITMAP_HELVETICA_12); ly -= lg;

    glColor3f(1.0f, 1.0f, 1.0f);
    sprintf(line, "Atomic No: %d", e->atomicNumber);
    drawText2D(px + 0.03f, ly, line, GLUT_BITMAP_HELVETICA_12); ly -= lg;

    glColor3f(0.95f, 0.4f, 0.4f);
    sprintf(line, "Protons  : %d", e->protons);
    drawText2D(px + 0.03f, ly, line, GLUT_BITMAP_HELVETICA_12); ly -= lg;

    glColor3f(0.4f, 0.6f, 1.0f);
    sprintf(line, "Neutrons : %d", e->neutrons);
    drawText2D(px + 0.03f, ly, line, GLUT_BITMAP_HELVETICA_12); ly -= lg;

    glColor3f(0.3f, 1.0f, 0.3f);
    sprintf(line, "Electrons: %d", e->protons);
    drawText2D(px + 0.03f, ly, line, GLUT_BITMAP_HELVETICA_12); ly -= lg;

    glColor3f(1.0f, 1.0f, 1.0f);
    sprintf(line, "Mass     : %.3f u", e->atomicMass);
    drawText2D(px + 0.03f, ly, line, GLUT_BITMAP_HELVETICA_12); ly -= lg;

    char shellStr[30] = "Shell    : ";
    for (int s = 0; s < e->shells; s++) {
        char part[5]; sprintf(part, "%d", e->shellConfig[s]);
        strcat(shellStr, part);
        if (s < e->shells - 1) strcat(shellStr, ", ");
    }
    drawText2D(px + 0.03f, ly, shellStr, GLUT_BITMAP_HELVETICA_12);
    ly -= lg * 1.3f;

    glColor3f(0.3f, 0.3f, 0.55f);
    glBegin(GL_LINES);
    glVertex2f(px+0.02f, ly+0.03f); glVertex2f(px+pw-0.02f, ly+0.03f);
    glEnd();
    ly -= 0.05f;

    /* Nucleus key */
    glColor3f(0.7f, 0.7f, 1.0f);
    drawText2D(px + 0.03f, ly, "NUCLEUS KEY", GLUT_BITMAP_HELVETICA_12);
    ly -= lg;

    glColor3f(0.95f, 0.15f, 0.15f);
    drawFilledCircle2D(px + 0.06f, ly + 0.02f, 0.016f, 12);
    glColor3f(1.0f, 1.0f, 1.0f);
    drawText2D(px + 0.10f, ly, "= Proton (red)", GLUT_BITMAP_HELVETICA_12);
    ly -= lg;

    glColor3f(0.15f, 0.35f, 0.95f);
    drawFilledCircle2D(px + 0.06f, ly + 0.02f, 0.016f, 12);
    glColor3f(1.0f, 1.0f, 1.0f);
    drawText2D(px + 0.10f, ly, "= Neutron (blue)", GLUT_BITMAP_HELVETICA_12);
    ly -= lg;

    glColor3f(0.2f, 1.0f, 0.2f);
    drawFilledCircle2D(px + 0.06f, ly + 0.02f, 0.013f, 12);
    glColor3f(1.0f, 1.0f, 1.0f);
    drawText2D(px + 0.10f, ly, "= Electron (green)", GLUT_BITMAP_HELVETICA_12);
    ly -= lg * 1.3f;

    glColor3f(0.3f, 0.3f, 0.55f);
    glBegin(GL_LINES);
    glVertex2f(px+0.02f, ly+0.03f); glVertex2f(px+pw-0.02f, ly+0.03f);
    glEnd();
    ly -= 0.05f;

    /* Shell colors */
    glColor3f(0.7f, 0.7f, 1.0f);
    drawText2D(px + 0.03f, ly, "SHELL COLORS", GLUT_BITMAP_HELVETICA_12);
    ly -= lg;

    float sdR[] = {0.20f,0.05f,0.00f,0.40f};
    float sdG[] = {1.00f,0.80f,0.60f,0.90f};
    float sdB[] = {0.20f,0.10f,0.30f,0.10f};
    char *sdesc[] = {"K shell = Lime green","L shell = Medium green",
                     "M shell = Teal green","N shell = Yellow-green"};
    for (int s = 0; s < 4; s++) {
        glColor3f(sdR[s], sdG[s], sdB[s]);
        drawFilledCircle2D(px + 0.06f, ly + 0.02f, 0.013f, 12);
        glColor3f(0.9f, 0.9f, 0.9f);
        drawText2D(px + 0.10f, ly, sdesc[s], GLUT_BITMAP_HELVETICA_10);
        ly -= lg * 0.9f;
    }
    ly -= lg * 0.4f;

    glColor3f(0.3f, 0.3f, 0.55f);
    glBegin(GL_LINES);
    glVertex2f(px+0.02f, ly+0.03f); glVertex2f(px+pw-0.02f, ly+0.03f);
    glEnd();
    ly -= 0.05f;

    /* Controls */
    glColor3f(0.7f, 0.7f, 1.0f);
    drawText2D(px + 0.03f, ly, "CONTROLS", GLUT_BITMAP_HELVETICA_12);
    ly -= lg;

    struct { char *key; char *desc; } ctrls[] = {
        {"Drag Mouse", "Rotate atom 360"},
        {"Scroll",     "Zoom in / out"},
        {"A",          "Toggle auto-spin"},
        {"P",          "Pause electrons"},
        {"+  /  -",    "Electron speed"},
        {"LEFT/RIGHT", "Browse elements"},
        {"UP/DOWN",    "Scroll this panel"},
        {"B",          "Back to table"},
    };
    for (int i = 0; i < 8; i++) {
        glColor3f(0.7f, 0.9f, 0.7f);
        drawText2D(px + 0.03f, ly, ctrls[i].key,  GLUT_BITMAP_HELVETICA_10);
        glColor3f(0.8f, 0.8f, 0.8f);
        drawText2D(px + 0.18f, ly, ctrls[i].desc, GLUT_BITMAP_HELVETICA_10);
        ly -= lg * 0.82f;
    }

    ly -= 0.03f;
    glColor3f(0.5f, 0.5f, 0.7f);
    char spinStr[30];
    sprintf(spinStr, "Auto-spin : %s", autoSpin ? "ON" : "OFF");
    drawText2D(px + 0.03f, ly, spinStr, GLUT_BITMAP_HELVETICA_10);

    /* Disable scissor clipping */
    glDisable(GL_SCISSOR_TEST);

    /* Scroll indicator bar */
    float barX = px + pw - 0.025f;
    float barH = ph - 0.05f;
    float barY = py + 0.025f;

    glColor3f(0.1f, 0.1f, 0.2f);
    drawRect2D(barX, barY, 0.018f, barH);

    float thumbH    = barH * 0.25f;
    float scrollPct = panelScroll / PANEL_SCROLL_MAX;
    float thumbY    = barY + barH - thumbH - scrollPct * (barH - thumbH);
    glColor3f(0.4f, 0.4f, 0.7f);
    drawRect2D(barX + 0.002f, thumbY, 0.014f, thumbH);

    glColor3f(0.4f, 0.4f, 0.6f);
    drawText2D(px + 0.04f, py + 0.03f,
               "UP / DOWN arrows to scroll", GLUT_BITMAP_HELVETICA_10);

    glEnable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW);  glPopMatrix();
}

/* 
   ||||||||||||||||||||||||||||||||||||||||||||||||||||||||||
   MEMBER 4 —Visible Surface Detection (Z-Buffer Algorithm)


   CONCEPTS USED:
   - Z-Buffer (Depth Buffer) algorithm for hidden surface removal
   - GL_DEPTH_TEST enables per-fragment depth comparison
   - glClear(GL_DEPTH_BUFFER_BIT) resets depth buffer each frame
   - glutSolidSphere renders with correct depth values so
     closer particles automatically occlude farther ones
   - Multiple overlapping spheres (protons + neutrons) are
     correctly composited using Z-buffer without manual sorting
   ============================================================ */

/*
 * Z-Buffer Visible Surface Detection
 * Nucleus = cluster of proton (red) and neutron (blue) spheres
 * Each glutSolidSphere writes depth values to the Z-buffer.
 * When spheres overlap, the Z-buffer keeps only the closest
 * fragment — this is the Z-buffer algorithm.
 *
 * Golden-angle spiral packing places particles so they fill
 * a spherical volume naturally, creating realistic nucleus.
 */
void drawNucleus3D() {
    Element *e = &elements[selectedElement];
    int total = e->protons + e->neutrons;

    /* Nucleus cluster radius scales with particle count */
    float clusterR = 0.08f + total * 0.012f;
    if (clusterR > 0.30f) clusterR = 0.30f;
    float particleR = 0.055f;

    for (int i = 0; i < total; i++) {
        /*
         * Golden-angle spiral: places each particle at a unique
         * position on a sphere surface without overlap
         * goldenAngle = 137.508 degrees (golden ratio * 360)
         */
        float goldenAngle = i * 137.508f * (PI / 180.0f);
        float t      = (total == 1) ? 0.0f : (float)i / (total - 1);
        float polar  = acosf(1.0f - 2.0f * t);
        float radius = (i == 0) ? 0.0f : clusterR * cbrtf((float)i / total);

        /* Convert spherical → Cartesian coordinates */
        float px = radius * sinf(polar) * cosf(goldenAngle);
        float py = radius * cosf(polar);
        float pz = radius * sinf(polar) * sinf(goldenAngle);

        glPushMatrix();
        glTranslatef(px, py, pz); /* position this particle */

        if (i < e->protons) {
            /* Proton — red */
            glColor3f(0.95f, 0.15f, 0.15f);
            /* glutSolidSphere writes depth values */
            glutSolidSphere(particleR, 16, 16);
            glColor3f(0.6f, 0.0f, 0.0f);
            glutWireSphere(particleR + 0.002f, 8, 8);
        } else {
            /* Neutron — blue */
            glColor3f(0.15f, 0.35f, 0.95f);
            glutSolidSphere(particleR, 16, 16);
            glColor3f(0.0f, 0.1f, 0.6f);
            glutWireSphere(particleR + 0.002f, 8, 8);
        }
        glPopMatrix();
    }

    /* Outer glow wireframe sphere around nucleus */
    glColor3f(1.0f, 0.85f, 0.2f);
    glutWireSphere(clusterR + 0.06f, 12, 8);
}

/*
   ||||||||||||||||||||||||||||||||||||||||||||||||||||||||||||
   MEMBER 5 —Animation & Double Buffering

   CONCEPTS USED:
   - Double buffering (GLUT_DOUBLE): renders to back buffer,
     swaps to front with glutSwapBuffers() — eliminates flicker
   - Timer-based animation: glutTimerFunc(16ms) creates ~60fps
     loop 
   - Keyframe-style timing: each shell has a speed multiplier
     so inner shells orbit faster (physically accurate)
   - animAngle increments each frame like a keyframe counter
   - Auto-spin: rotY increments automatically for continuous
     rotation without user input
   ============================================================ */

/*
 * Animation (Electron Orbit)
 * Each electron position = base angle + (animAngle * speed)
 * animAngle increases every timer tick → smooth orbit animation
 * Different speedMult per shell = keyframe-style timing
 *
 * Shell colors (green shades) for visual clarity:
 * K=lime, L=medium green, M=teal, N=yellow-green
 */
void drawElectronShells3D() {
    Element *e = &elements[selectedElement];

    float shellRadii[] = {0.55f, 0.90f, 1.25f, 1.60f};

    /*
     * (Member 3): Shell tilt angles applied by Member 3
     * in drawAtomView using glRotatef before calling this function.
     * Here we use glPushMatrix/glRotatef per shell for individual tilts.
     */
    float tiltX[] = {  0.0f,  55.0f,  25.0f, 70.0f};
    float tiltZ[] = {  0.0f,  30.0f, -45.0f, 15.0f};

    /*
     * Keyframe timing: inner shells orbit faster
     * speedMult acts like a keyframe interval multiplier
     */
    float speedMult[] = {3.5f, 2.2f, 1.4f, 1.0f};

    /* Green shades per shell for visual differentiation */
    float glowR[] = {0.20f, 0.05f, 0.00f, 0.40f};
    float glowG[] = {1.00f, 0.80f, 0.60f, 0.90f};
    float glowB[] = {0.20f, 0.10f, 0.30f, 0.10f};
    float coreR[] = {0.50f, 0.20f, 0.10f, 0.70f};
    float coreG[] = {1.00f, 0.95f, 0.80f, 1.00f};
    float coreB[] = {0.50f, 0.20f, 0.40f, 0.20f};
    char *shellNames[] = {"K","L","M","N"};

    for (int s = 0; s < e->shells; s++) {
        int numE = e->shellConfig[s];
        if (numE == 0) continue;
        float r = shellRadii[s];

        glPushMatrix();
        /* Each shell has unique 3D tilt (Member 3's concept) */
        glRotatef(tiltX[s], 1.0f, 0.0f, 0.0f);
        glRotatef(tiltZ[s], 0.0f, 0.0f, 1.0f);

        /* Orbit ring — circle using GL_LINE_LOOP */
        glColor3f(glowR[s]*0.4f, glowG[s]*0.4f, glowB[s]*0.4f);
        glBegin(GL_LINE_LOOP);
        for (int j = 0; j < 80; j++) {
            float a = 2.0f * PI * j / 80;
            glVertex3f(r * cosf(a), 0.0f, r * sinf(a));
        }
        glEnd();

        for (int el = 0; el < numE; el++) {
            /* Evenly space electrons around orbit */
            float baseAngle = (2.0f * PI * el) / numE;

            /*
             * Animation keyframe:
             * currentAngle = fixed base + animated offset
             * animAngle grows each timer tick like a frame counter
             * speedMult makes inner shells orbit faster
             */
            float curAngle = baseAngle;
            if (!pauseAnim)
                curAngle += animAngle * speedMult[s] * electronSpeed * PI / 180.0f;

            float ex = r * cosf(curAngle);
            float ez = r * sinf(curAngle);

            glPushMatrix();
            glTranslatef(ex, 0.0f, ez);

            /* Outer glow */
            glColor3f(glowR[s], glowG[s], glowB[s]);
            glutSolidSphere(0.055f, 12, 12);

            /* Inner core */
            glColor3f(coreR[s], coreG[s], coreB[s]);
            glutSolidSphere(0.032f, 10, 10);

            /* White center */
            glColor3f(1.0f, 1.0f, 1.0f);
            glutSolidSphere(0.012f, 8, 8);
            glPopMatrix();
        }

        /* Shell label */
        glColor3f(0.5f, 0.5f, 0.8f);
        glRasterPos3f(r + 0.08f, 0.0f, 0.0f);
        char *lbl = shellNames[s];
        while (*lbl) glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12, *lbl++);

        glPopMatrix();
    }
}

/*
   ||||||||||||||||||||||||||||||||||||||||||||||||||||||||||||
   MEMBER 3 —3D Transformations & Perspective Projection

   CONCEPTS USED:
   - Perspective projection: gluPerspective(fov, aspect, near, far)
     creates a viewing frustum — distant objects appear smaller
   - Camera placement: gluLookAt(eye, center, up) defines the
     3D view coordinate system
   - 3D rotation: glRotatef(angle, x, y, z) applies rotation
     matrix around an arbitrary axis
   - Zoom: moving camera along Z axis changes apparent size
   - Model-View matrix stack: glPushMatrix/glPopMatrix for
     hierarchical transformations
   ============================================================ */

/*
 * 3D Transformations + Perspective Projection
 * Sets up the full 3D scene for the atom view
 */
void drawAtomView() {
    /* Draw 2D star background first (before 3D projection) */
    drawStarBackground();

    /* Perspective Projection Matrix
     * gluPerspective sets up a frustum projection:
     *   45.0f  = field of view angle (degrees)
     *   winW/winH = aspect ratio
     *   0.1f   = near clipping plane
     *   100.0f = far clipping plane
     * Objects further from camera appear smaller (perspective)
     */
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(45.0f, (float)winW / winH, 0.1f, 100.0f);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    /*
     * Camera / View Transformation (gluLookAt)
     * eye    = (0, 0, 5/zoom) — camera position on Z axis
     * center = (0, 0, 0)      — looking at origin
     * up     = (0, 1, 0)      — Y axis is "up"
     * Increasing zoom moves camera closer → larger atom
     */
    gluLookAt(0.0, 0.0, 5.0 / zoomLevel,
              0.0, 0.0, 0.0,
              0.0, 1.0, 0.0);

    /*
     * Enable Z-Buffer (Member 4's concept)
     * Must be enabled here before drawing 3D objects
     */
    glEnable(GL_DEPTH_TEST);
    glClear(GL_DEPTH_BUFFER_BIT);

    /*
     * 3D Rotation Transformations
     * glRotatef applies a rotation matrix to ModelView matrix
     * rotX = mouse vertical drag   → tilt atom up/down
     * rotY = mouse horizontal drag → spin atom left/right
     * (also incremented by auto-spin timer)
     */
    glRotatef(rotX, 1.0f, 0.0f, 0.0f);  /* X-axis rotation */
    glRotatef(rotY, 0.0f, 1.0f, 0.0f);  /* Y-axis rotation */

    /* Draw nucleus (Member 4) */
    drawNucleus3D();

    /* Draw electron shells (Member 5) */
    drawElectronShells3D();

    /* Draw info panel overlay (Member 2 ) */
    drawInfoPanel();

    /* Title overlay in 2D */
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    gluOrtho2D(-1.0, 1.0, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);  glPushMatrix(); glLoadIdentity();
    glDisable(GL_DEPTH_TEST);

    glColor3f(1.0f, 1.0f, 1.0f);
    char title[60];
    sprintf(title, "%s  (Z=%d)  — 3D Atom View",
            elements[selectedElement].name,
            elements[selectedElement].atomicNumber);
    drawText2D(-0.42f, 0.90f, title, GLUT_BITMAP_HELVETICA_18);

    glEnable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW);  glPopMatrix();
}

/* ============================================================
   MEMBER 2 — Display Callback
   Decides which screen to draw based on currentScreen state
   ============================================================ */
void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    if (currentScreen == 0) {
        /* 2D orthographic for periodic table */
        glMatrixMode(GL_PROJECTION); glLoadIdentity();
        gluOrtho2D(-1.0, 1.0, -1.0, 1.0);
        glMatrixMode(GL_MODELVIEW);  glLoadIdentity();
        glDisable(GL_DEPTH_TEST);
        drawPeriodicTable();
    } else {
        drawAtomView();
    }

    /*
     * Double Buffering (Member 5)
     * glutSwapBuffers swaps back→front buffer
     * eliminates flickering during animation
     */
    glutSwapBuffers();
}

/* ============================================================
   MEMBER 5 — Timer Callback
   ~60fps animation loop using glutTimerFunc
   ============================================================ */
void timer(int value) {
    /*
     * Animation frame update
     * animAngle increments each frame like a frame counter
     * electronSpeed scales how fast angle grows
     */
    if (!pauseAnim) {
        animAngle += 1.0f * electronSpeed;
        if (animAngle >= 360.0f) animAngle = 0.0f;
    }

    /*
     * Auto-spin
     * Continuously increments rotY → smooth Y-axis rotation
     * without user input (like a looping keyframe animation)
     */
    if (autoSpin && currentScreen == 1) {
        rotY += 0.4f;
        if (rotY >= 360.0f) rotY = 0.0f;
    }

    glutPostRedisplay();
    glutTimerFunc(16, timer, 0); /* reschedule next frame at 16ms */
}

/* ============================================================
   MEMBER 2 — Mouse Button Callback
   Handles click detection and coordinate transformation
   ============================================================ */
void mouseButton(int button, int state, int x, int y) {
    /* Scroll wheel zoom (Member 3's zoom concept) */
    if (currentScreen == 1) {
        if (button == 3) { zoomLevel += 0.1f; if(zoomLevel>ZOOM_MAX)zoomLevel=ZOOM_MAX; glutPostRedisplay(); return; }
        if (button == 4) { zoomLevel -= 0.1f; if(zoomLevel<ZOOM_MIN)zoomLevel=ZOOM_MIN; glutPostRedisplay(); return; }
    }

    if (button == GLUT_LEFT_BUTTON) {
        if (state == GLUT_DOWN) {
            mouseDown  = 1;
            lastMouseX = x;
            lastMouseY = y;

            if (currentScreen == 0) {
                /*
                 * 2D Coordinate Transformation
                 * Convert mouse pixel (x,y) to GL world coords (-1 to +1)
                 * glX = (mouseX / windowWidth)  * 2 - 1
                 * glY = 1 - (mouseY / windowHeight) * 2
                 * (Y is flipped because GLUT y=0 is top, GL y=0 is center)
                 */
                float glX = ((float)x / winW) * 2.0f - 1.0f;
                float glY = 1.0f - ((float)y / winH) * 2.0f;

                float cellW=0.215f, cellH=0.165f, padX=0.008f, padY=0.012f;
                float sX=-0.95f, sY=0.68f;

                for (int i = 0; i < MAX_ELEMENTS; i++) {
                    Element *e = &elements[i];
                    float cx = sX + (e->col-1)*(cellW+padX);
                    float cy = sY - (e->row-1)*(cellH+padY);
                    if (glX>=cx && glX<=cx+cellW && glY<=cy && glY>=cy-cellH) {
                        selectedElement = i;
                        currentScreen   = 1;
                        rotX=20.0f; rotY=0.0f; zoomLevel=1.0f; panelScroll=0.0f;
                        glutPostRedisplay();
                        return;
                    }
                }
            }
        } else {
            mouseDown = 0;
        }
    }
}

/* ============================================================
   MEMBER 3 — Mouse Drag Callback
   Drag distance converted to rotation angles → glRotatef
   ============================================================ */
void mouseDrag(int x, int y) {
    if (mouseDown && currentScreen == 1) {
        /*
         * Interactive 3D Rotation
         * Mouse delta → rotation angle
         * 0.5 degrees per pixel of mouse movement
         * Applied via glRotatef in drawAtomView
         */
        rotY += (x - lastMouseX) * 0.5f;
        rotX += (y - lastMouseY) * 0.5f;
        lastMouseX = x;
        lastMouseY = y;
        glutPostRedisplay();
    }
}

/* ============================================================
   MEMBER 2 — Mouse Passive (hover)
   Same coordinate transformation as click detection
   ============================================================ */
void mousePassive(int x, int y) {
    if (currentScreen != 0) return;

    /* 2D coordinate transform (same as click) */
    float glX = ((float)x / winW) * 2.0f - 1.0f;
    float glY = 1.0f - ((float)y / winH) * 2.0f;

    float cellW=0.215f, cellH=0.165f, padX=0.008f, padY=0.012f;
    float sX=-0.95f, sY=0.68f;

    int nh = -1;
    for (int i = 0; i < MAX_ELEMENTS; i++) {
        Element *e = &elements[i];
        float cx = sX + (e->col-1)*(cellW+padX);
        float cy = sY - (e->row-1)*(cellH+padY);
        if (glX>=cx && glX<=cx+cellW && glY<=cy && glY>=cy-cellH) { nh=i; break; }
    }
    if (nh != hoveredElement) { hoveredElement=nh; glutPostRedisplay(); }
}

/* ============================================================
   MEMBER 2 — Keyboard Callback
   ============================================================ */
void keyboard(unsigned char key, int x, int y) {
    if (currentScreen == 1) {
        switch(key) {
            case 'b': case 'B': currentScreen=0; break;
            /* controls — passed to Member 5's variables */
            case 'a': case 'A': autoSpin=!autoSpin; break;
            case 'p': case 'P': pauseAnim=!pauseAnim; break;
            case '+': case '=': electronSpeed+=0.3f; if(electronSpeed>5.0f)electronSpeed=5.0f; break;
            case '-': case '_': electronSpeed-=0.3f; if(electronSpeed<0.1f)electronSpeed=0.1f; break;
        }
    }
    glutPostRedisplay();
}

/* ============================================================
   MEMBER 2 — Special Keys
   Left/Right = element browsing
   Up/Down    = panel scroll (2D translation)
   ============================================================ */
void specialKey(int key, int x, int y) {
    if (currentScreen == 1) {
        switch(key) {
            case GLUT_KEY_RIGHT:
                selectedElement=(selectedElement+1)%MAX_ELEMENTS;
                rotX=20.0f; rotY=0.0f; zoomLevel=1.0f; panelScroll=0.0f; break;
            case GLUT_KEY_LEFT:
                selectedElement=(selectedElement-1+MAX_ELEMENTS)%MAX_ELEMENTS;
                rotX=20.0f; rotY=0.0f; zoomLevel=1.0f; panelScroll=0.0f; break;
            /*
             * 2D Translation
             * panelScroll shifts panel content — equivalent to
             * translating the content's Y coordinate
             */
            case GLUT_KEY_DOWN:
                panelScroll += PANEL_SCROLL_STEP;
                if (panelScroll > PANEL_SCROLL_MAX) panelScroll = PANEL_SCROLL_MAX; break;
            case GLUT_KEY_UP:
                panelScroll -= PANEL_SCROLL_STEP;
                if (panelScroll < 0.0f) panelScroll = 0.0f; break;
        }
    }
    glutPostRedisplay();
}

/* ============================================================
   MEMBER 1 — Reshape Callback
   Updates viewport when window is resized or maximized
   winW/winH tracked so all coordinate math stays correct
   ============================================================ */
void reshape(int w, int h) {
    if (h == 0) h = 1;
    winW = w;
    winH = h;
    glViewport(0, 0, w, h); /* Sets the drawing area to full window */
}

/* ============================================================
   MAIN — Entry Point
   Sets up GLUT window and registers all callbacks
   GLUT_DOUBLE enables double buffering
   ============================================================ */
int main(int argc, char **argv) {
    initStars();

    glutInit(&argc, argv);

    /*
     * Double Buffering
     * GLUT_DOUBLE: two frame buffers (front + back)
     * GLUT_DEPTH:  enables Z-buffer
     */
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(WINDOW_WIDTH, WINDOW_HEIGHT);
    glutInitWindowPosition(80, 40);
    glutCreateWindow("Atom Explorer — Interactive Periodic Table & 3D Atom Viewer");
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);

    /* Register all callbacks */
    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutMouseFunc(mouseButton);
    glutMotionFunc(mouseDrag);
    glutPassiveMotionFunc(mousePassive);
    glutKeyboardFunc(keyboard);
    glutSpecialFunc(specialKey);
    glutTimerFunc(16, timer, 0); /* Start animation loop */

    glutMainLoop();
    return 0;
}
