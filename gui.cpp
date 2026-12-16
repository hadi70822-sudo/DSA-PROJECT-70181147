// 3D (isometric) screen for the warehouse. Uses the same backend and database as main.cpp.
#include <windows.h>
#include <GL/gl.h>
#include <string>
#include <cstdio>
#include <cmath>
#include "AppCore.h"

static Inventory inv; static Warehouse wh; static TaskManager tasks; static ActivityLog actLog;
static SqliteDatabase database; static SqliteDatabase* db = nullptr;
static SimulationController sim(wh, inv, tasks, actLog);
static vector<unique_ptr<Robot>> robots;

struct Frame { Position pos[5]; bool carry[5]; };
static vector<Frame> frames; static double playAt = 0;
static HWND view, cbProduct, edQty, cbPriority, cbAlgo, lbOrders, stMsg, edName, edRow, edCol;
static HDC dc; static float zoom = 5.6f, yaw = -45;

static Frame snapshot() {
    Frame f = {};
    for (int i = 0; i < (int)robots.size() && i < 5; i++) {
        f.pos[i] = robots[i]->getPosition();
        for (int o = 0; o < tasks.getOrderCount(); o++) {
            const Order& ord = tasks.getOrderAt(o);
            if (ord.getAssignedRobotId() != i + 1 || ord.getStatus() == OrderStatus::Completed ||
                ord.getStatus() == OrderStatus::Failed || ord.getStatus() == OrderStatus::Cancelled) continue;
            for (int l = 0; l < ord.getLineCount(); l++)
                if (ord.getLine(l).pickedUp && !ord.getLine(l).delivered) f.carry[i] = true;
        }
    }
    return f;
}
struct Recorder : SimulationObserver {
    MovementRecorder moves;
    void onRobotMoved(int id, Position a, Position b) override { moves.onRobotMoved(id, a, b); }
    void onStepFinished(int s) override { moves.onStepFinished(s); frames.push_back(snapshot()); }
};

// ---------- Drawing ----------
struct Color { float r, g, b; };
static const Color CARD = {.90f, .73f, .42f}, TAPE = {.98f, .90f, .66f}, DARK = {.16f, .18f, .21f},
    WHITE = {.90f, .92f, .95f}, ORANGE = {.94f, .34f, .17f}, FLOOR = {.62f, .62f, .63f},
    WALL = {.69f, .75f, .83f}, YELLOW = {.98f, .78f, .10f}, WOOD = {.70f, .49f, .24f};
static void shade(Color c, float k) { glColor3f(c.r * k, c.g * k, c.b * k); }

// Box standing on height y, centred at x,z. Three face tones give the flat isometric look.
static void box(float x, float y, float z, float w, float h, float d, Color c) {
    float a = x - w / 2, b = x + w / 2, e = z - d / 2, f = z + d / 2, t = y + h;
    glBegin(GL_QUADS);
    shade(c, 1.0f);  glVertex3f(a, t, e); glVertex3f(a, t, f); glVertex3f(b, t, f); glVertex3f(b, t, e);
    shade(c, .84f);  glVertex3f(a, y, f); glVertex3f(b, y, f); glVertex3f(b, t, f); glVertex3f(a, t, f);
                     glVertex3f(a, y, e); glVertex3f(a, t, e); glVertex3f(b, t, e); glVertex3f(b, y, e);
    shade(c, .66f);  glVertex3f(b, y, e); glVertex3f(b, t, e); glVertex3f(b, t, f); glVertex3f(b, y, f);
                     glVertex3f(a, y, e); glVertex3f(a, y, f); glVertex3f(a, t, f); glVertex3f(a, t, e);
    glEnd();
}
static void carton(float x, float y, float z, float s) {
    box(x, y, z, s, s * .8f, s, CARD);
    box(x, y + s * .8f, z, s * .22f, .006f, s, TAPE);
}
static void disc(float x, float y, float z, float r, float h, Color c) {
    for (int i = 0; i < 20; i++) {
        float a = i * .314159f, b = (i + 1) * .314159f;
        shade(c, .65f + .2f * (float)std::fabs(std::sin(a)));
        glBegin(GL_QUADS);
        glVertex3f(x + r * std::cos(a), y, z + r * std::sin(a)); glVertex3f(x + r * std::cos(b), y, z + r * std::sin(b));
        glVertex3f(x + r * std::cos(b), y + h, z + r * std::sin(b)); glVertex3f(x + r * std::cos(a), y + h, z + r * std::sin(a));
        glEnd();
        shade(c, 1);
        glBegin(GL_TRIANGLES);
        glVertex3f(x, y + h, z); glVertex3f(x + r * std::cos(b), y + h, z + r * std::sin(b));
        glVertex3f(x + r * std::cos(a), y + h, z + r * std::sin(a));
        glEnd();
    }
}
static void label(float x, float y, float z, const string& s) {
    glDisable(GL_DEPTH_TEST);
    glColor3f(.05f, .07f, .12f); glRasterPos3f(x, y, z);
    glCallLists((GLsizei)s.size(), GL_UNSIGNED_BYTE, s.c_str());
    glEnable(GL_DEPTH_TEST);
}
static void rack(float x, float z, float w, int cartons) {
    for (int i = 0; i < 4; i++)
        box(x + (i % 2 ? w : -w) / 2, 0, z + (i / 2 ? .38f : -.38f), .05f, 1.35f, .05f, DARK);
    for (int lv = 0; lv < 3; lv++) {
        float y = .10f + lv * .44f;
        box(x, y, z, w, .04f, .80f, DARK);
        for (int i = 0; i < 4 && lv * 4 + i < cartons; i++)
            carton(x + (i % 2 ? .19f : -.19f) * w / .82f, y + .04f, z + (i / 2 ? .18f : -.18f), .30f);
    }
}
static void arm(float x, float z) {
    box(x, 0, z, .90f, .08f, .90f, WHITE);
    disc(x, .08f, z, .30f, .16f, DARK);
    box(x, .24f, z, .24f, .62f, .24f, ORANGE);
    box(x + .18f, .80f, z, .60f, .18f, .20f, ORANGE);
    box(x + .46f, .55f, z, .10f, .28f, .10f, WHITE);
    carton(x + .46f, .34f, z, .22f);
}
static void robot(float x, float z, int i, bool carrying) {
    const Color stripe[5] = {ORANGE, YELLOW, {.2f, .6f, .9f}, {.3f, .75f, .4f}, {.65f, .4f, .85f}};
    float top;
    if (i % 2 == 0) {               // round carrier
        disc(x, .02f, z, .34f, .10f, DARK); disc(x, .12f, z, .32f, .10f, WHITE);
        disc(x, .22f, z, .18f, .03f, stripe[i]); top = .25f;
    } else {                        // tracked robot with a head
        box(x, .02f, z - .22f, .66f, .18f, .14f, DARK); box(x, .02f, z + .22f, .66f, .18f, .14f, DARK);
        box(x, .12f, z, .50f, .14f, .34f, WHITE);
        box(x - .14f, .26f, z, .20f, .36f, .28f, WHITE); box(x - .14f, .46f, z + .145f, .14f, .05f, .01f, stripe[i]);
        disc(x - .14f, .64f, z, .11f, .15f, WHITE); box(x - .03f, .68f, z, .03f, .06f, .12f, DARK); top = .26f;
    }
    if (carrying) carton(x + (i % 2 ? .12f : 0), top, z, .28f);
}
static void draw() {
    RECT rc; GetClientRect(view, &rc);
    float aspect = rc.right / (float)(rc.bottom ? rc.bottom : 1);
    glViewport(0, 0, rc.right, rc.bottom);
    glClearColor(.55f, .55f, .57f, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    glOrtho(-zoom * aspect, zoom * aspect, -zoom, zoom, -50, 50);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glRotatef(35.264f, 1, 0, 0); glRotatef(yaw, 0, 1, 0); glTranslatef(-2.5f, -.4f, -2.5f);

    box(2.5f, -.12f, 2.5f, 12, .10f, 12, FLOOR);
    glColor3f(.72f, .72f, .74f);
    glBegin(GL_LINES);
    for (float g = -3.5f; g <= 8.5f; g += 1) {
        glVertex3f(g, 0, -3.5f); glVertex3f(g, 0, 8.5f); glVertex3f(-3.5f, 0, g); glVertex3f(8.5f, 0, g);
    }
    glEnd();
    for (int i = 0; i < 31; i++) {                 // yellow-black safety lines around the work area
        float p = -.6f + i * .2f + .1f; Color c = i % 2 ? DARK : YELLOW;
        box(p, 0, -.65f, .2f, .01f, .12f, c); box(p, 0, 5.65f, .2f, .01f, .12f, c);
        box(-.65f, 0, p, .12f, .01f, .2f, c); box(5.65f, 0, p, .12f, .01f, .2f, c);
    }
    box(2.5f, 0, -3.5f, 12, 2.2f, .15f, WALL); box(-3.5f, 0, 2.5f, .15f, 2.2f, 12, WALL);
    for (int i = 0; i < 6; i++) box(-3.40f, 1.45f + i * .09f, 5, .02f, .045f, 1.0f, DARK);
    for (int i = 0; i < 5; i++) { rack(-.3f + i * 1.45f, -2.2f, 1.25f, 12); }
    for (int i = 0; i < 3; i++) rack(-2.3f, .2f + i * 1.3f, .85f, 12);
    for (int i = 0; i < 4; i++) box(7.0f, i * .14f, .6f, .9f, .08f, .9f, WOOD);        // pallets
    box(7.1f, 0, 3.2f, .9f, .12f, .9f, YELLOW); carton(6.9f, .12f, 3.0f, .35f); carton(7.3f, .12f, 3.4f, .35f);
    box(1.0f, 0, 7.0f, .8f, .08f, .8f, WHITE); carton(1.0f, .08f, 7.0f, .55f);          // weighing scale
    box(1.5f, 0, 6.7f, .06f, .8f, .06f, WHITE); box(1.5f, .8f, 6.7f, .35f, .22f, .05f, DARK);

    Position p = wh.getPackingStation();           // packing station: conveyor and gantry
    box((float)p.col, .01f, (float)p.row, .95f, .02f, .95f, YELLOW);
    box(p.col - 1.0f, .28f, (float)p.row, 1.1f, .16f, .60f, WHITE);
    for (int i = 0; i < 6; i++) box(p.col - 1.45f + i * .18f, .44f, (float)p.row, .08f, .03f, .50f, DARK);
    for (int i = 0; i < 4; i++) box(p.col - 1.45f + (i % 2) * .9f, 0, p.row + (i / 2 ? .25f : -.25f), .06f, .28f, .06f, DARK);
    carton(p.col - 1.2f, .47f, (float)p.row, .28f);
    box(p.col - 1.9f, 0, p.row - .5f, .18f, 1.9f, .18f, WHITE); box(p.col - 1.9f, 0, p.row + .5f, .18f, 1.9f, .18f, WHITE);
    box(p.col - 1.9f, 1.9f, (float)p.row, .30f, .25f, 1.3f, WHITE); box(p.col - 1.7f, 1.2f, (float)p.row, .12f, .7f, .12f, ORANGE);
    label((float)p.col, .08f, (float)p.row, "PACKING");

    for (int r = 0; r < Warehouse::ROWS; r++)
        for (int c = 0; c < Warehouse::COLS; c++)
            if (wh.getCell(r, c) == Warehouse::OBSTACLE) arm((float)c, (float)r);
    Product items[Inventory::MAX_PRODUCTS];
    int n = inv.copyProductsToArray(items, Inventory::MAX_PRODUCTS);
    for (int i = 0; i < n; i++) {
        Position s = items[i].getPosition();
        int q = items[i].getQuantity();
        rack((float)s.col, (float)s.row, .82f, q > 12 ? 12 : q);
        label((float)s.col - .2f, 1.55f, (float)s.row, to_string(items[i].getId()) + " x" + to_string(q));
    }

    bool playing = playAt + 1 < frames.size();
    Frame now = playing ? frames[(int)playAt] : snapshot();
    Frame next = playing ? frames[(int)playAt + 1] : now;
    float t = (float)(playAt - (int)playAt);
    for (int i = 0; i < (int)robots.size(); i++) {
        float x = now.pos[i].col + (next.pos[i].col - now.pos[i].col) * t;
        float z = now.pos[i].row + (next.pos[i].row - now.pos[i].row) * t;
        robot(x, z, i, next.carry[i]);
        label(x, 1.0f, z, "R" + to_string(i + 1));
    }
    SwapBuffers(dc);
}

// ---------- Actions ----------
static string text(HWND h) { char b[128] = ""; GetWindowTextA(h, b, sizeof b); return b; }
static void say(const string& s) { SetWindowTextA(stMsg, s.c_str()); }
static void refreshLists() {
    int sel = (int)SendMessageA(cbProduct, CB_GETCURSEL, 0, 0);
    SendMessageA(cbProduct, CB_RESETCONTENT, 0, 0); SendMessageA(lbOrders, LB_RESETCONTENT, 0, 0);
    Product items[Inventory::MAX_PRODUCTS];
    int n = inv.copyProductsToArray(items, Inventory::MAX_PRODUCTS);
    for (int i = 0; i < n; i++) {
        string s = to_string(items[i].getId()) + "  " + items[i].getName() + "  (" + to_string(items[i].getAvailableQuantity()) + ")";
        SendMessageA(cbProduct, CB_ADDSTRING, 0, (LPARAM)s.c_str());
        SendMessageA(cbProduct, CB_SETITEMDATA, i, items[i].getId());
    }
    SendMessageA(cbProduct, CB_SETCURSEL, sel < 0 ? 0 : sel, 0);
    for (int i = tasks.getOrderCount() - 1; i >= 0; i--) {
        const Order& o = tasks.getOrderAt(i);
        string s = "Order " + to_string(o.getId()) + "   " + orderStatusToString(o.getStatus());
        int at = (int)SendMessageA(lbOrders, LB_ADDSTRING, 0, (LPARAM)s.c_str());
        SendMessageA(lbOrders, LB_SETITEMDATA, at, o.getId());
    }
}
static void action(int id) {
    if (playAt + 1 < frames.size()) { say("Wait: robots are still moving."); return; }
    int sel = (int)SendMessageA(cbProduct, CB_GETCURSEL, 0, 0);
    int product = sel < 0 ? 0 : (int)SendMessageA(cbProduct, CB_GETITEMDATA, sel, 0);
    int qty = atoi(text(edQty).c_str());
    if (id == 1) {                                   // create order
        int oid = 1;
        while (tasks.hasOrderId(oid) || (db && db->orderExists(oid))) oid++;
        Order order(oid, (int)SendMessageA(cbPriority, CB_GETCURSEL, 0, 0));
        order.addLine(product, qty);
        say(tasks.acceptOrder(order, inv, wh, &actLog) ? "Order " + to_string(oid) + " accepted." : "Rejected: check quantity and stock.");
    } else if (id == 2) {                            // run: simulate first, then play it back
        sim.setPathMode(SendMessageA(cbAlgo, CB_GETCURSEL, 0, 0) == 1 ? PathMode::DIJKSTRA : PathMode::BFS);
        Recorder rec;
        rec.moves.start(sim.getStats().simulationSteps);
        frames.assign(1, snapshot()); playAt = 0;
        sim.setObserver(&rec); sim.runSimulation(); sim.setObserver(nullptr);
        saveRun(db, rec.moves, sim.getStats());
        say("Completed orders: " + to_string(sim.getStats().ordersCompleted));
    } else if (id == 3) {                            // restock
        say(qty > 0 && inv.restockProduct(product, qty) ? "Restocked." : "Restock failed.");
    } else if (id == 4) {                            // cancel selected order
        int at = (int)SendMessageA(lbOrders, LB_GETCURSEL, 0, 0);
        bool ok = at >= 0 && tasks.cancelOrder((int)SendMessageA(lbOrders, LB_GETITEMDATA, at, 0), inv, &actLog);
        say(ok ? "Order cancelled." : "Select a pending order.");
    } else if (id == 5) {                            // add product
        int pid = 101; Product found;
        while (inv.getProductById(pid, found)) pid++;
        string name = text(edName), row = text(edRow), col = text(edCol);
        bool ok = !name.empty() && !row.empty() && !col.empty() && qty >= 0 &&
                  addShelfProduct(inv, wh, Product(pid, name, qty, 100, atoi(row.c_str()), atoi(col.c_str())));
        say(ok ? "Product " + to_string(pid) + " added." : "Rejected: cell in use or unreachable.");
    }
    syncAll(db, inv, tasks, robots);
    refreshLists();
}

// ---------- Window ----------
static HWND control(HWND parent, const char* cls, const char* txt, DWORD style, int x, int y, int w, int h, int id = 0) {
    HWND c = CreateWindowExA(0, cls, txt, WS_CHILD | WS_VISIBLE | style, x, y, w, h, parent, (HMENU)(INT_PTR)id, nullptr, nullptr);
    SendMessageA(c, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
    return c;
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_COMMAND && HIWORD(w) == BN_CLICKED && LOWORD(w) >= 1 && LOWORD(w) <= 5) action(LOWORD(w));
    if (m == WM_SIZE && view) MoveWindow(view, 270, 0, LOWORD(l) - 270, HIWORD(l), TRUE);
    if (m == WM_MOUSEWHEEL) { zoom *= (short)HIWORD(w) > 0 ? .9f : 1.1f; }
    if (m == WM_KEYDOWN && (w == VK_LEFT || w == VK_RIGHT)) yaw += w == VK_LEFT ? -5 : 5;
    if (m == WM_DESTROY) PostQuitMessage(0);
    return DefWindowProcA(h, m, w, l);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int) {
    cout.rdbuf(nullptr);                             // no console in this program
    SetProcessDPIAware();
    wh.setPackingStation(5, 0);
    wh.placeObstacle(3, 3);
    if (database.open()) db = &database;
    vector<Product> saved;
    if (db && db->loadProducts(saved) && !saved.empty()) {
        for (auto& p : saved) addShelfProduct(inv, wh, p);
    } else {
        addShelfProduct(inv, wh, Product(101, "USB Cable", 25, 450.0, 2, 3));
        addShelfProduct(inv, wh, Product(102, "Mechanical Keyboard", 15, 3500.0, 1, 1));
        addShelfProduct(inv, wh, Product(103, "Wireless Mouse", 10, 1200.0, 4, 4));
        addShelfProduct(inv, wh, Product(104, "Headset", 8, 3200.0, 1, 4));
    }
    const Position starts[5] = {{0, 0}, {0, 5}, {5, 5}, {0, 2}, {5, 2}};
    for (int i = 0; i < 5; i++) {
        Position at = starts[i];
        for (int cell = 0; !wh.isFree(at.row, at.col) && cell < 36; cell++) at = {cell / 6, cell % 6};
        robots.push_back(unique_ptr<Robot>(new Robot(i + 1, at.row, at.col, 100)));
        if (robots.back()->deploy(wh)) sim.addRobot(robots.back().get());
    }
    restoreOrders(db, tasks, inv);
    syncAll(db, inv, tasks, robots);

    WNDCLASSA wc = {};
    wc.lpfnWndProc = proc; wc.hInstance = inst; wc.lpszClassName = "wh";
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassA(&wc);
    wc.lpfnWndProc = DefWindowProcA; wc.lpszClassName = "gl"; wc.style = CS_OWNDC; wc.hbrBackground = nullptr;
    RegisterClassA(&wc);
    HWND win = CreateWindowA("wh", "Autonomous Warehouse - 3D", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                             CW_USEDEFAULT, CW_USEDEFAULT, 1280, 760, nullptr, nullptr, inst, nullptr);
    control(win, "STATIC", "Product (available)", 0, 12, 12, 240, 18);
    cbProduct = control(win, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL, 12, 32, 246, 200);
    control(win, "STATIC", "Quantity", 0, 12, 66, 80, 18);
    edQty = control(win, "EDIT", "2", WS_BORDER | ES_NUMBER, 100, 64, 60, 24);
    control(win, "STATIC", "Priority", 0, 12, 98, 80, 18);
    cbPriority = control(win, "COMBOBOX", "", CBS_DROPDOWNLIST, 100, 94, 158, 120);
    for (const char* s : {"Normal", "Urgent 1", "Urgent 2", "Urgent 3"}) SendMessageA(cbPriority, CB_ADDSTRING, 0, (LPARAM)s);
    control(win, "BUTTON", "Create Order", 0, 12, 128, 120, 30, 1);
    control(win, "BUTTON", "Restock", 0, 138, 128, 120, 30, 3);
    cbAlgo = control(win, "COMBOBOX", "", CBS_DROPDOWNLIST, 12, 170, 120, 80);
    for (const char* s : {"BFS", "Dijkstra"}) SendMessageA(cbAlgo, CB_ADDSTRING, 0, (LPARAM)s);
    SendMessageA(cbPriority, CB_SETCURSEL, 0, 0); SendMessageA(cbAlgo, CB_SETCURSEL, 0, 0);
    control(win, "BUTTON", "RUN ROBOTS", 0, 138, 168, 120, 30, 2);
    lbOrders = control(win, "LISTBOX", "", WS_BORDER | WS_VSCROLL, 12, 208, 246, 180);
    control(win, "BUTTON", "Cancel selected order", 0, 12, 392, 246, 28, 4);
    control(win, "STATIC", "New product: name, row, column (0-5)", 0, 12, 436, 246, 18);
    edName = control(win, "EDIT", "", WS_BORDER, 12, 456, 140, 24);
    edRow = control(win, "EDIT", "", WS_BORDER | ES_NUMBER, 160, 456, 45, 24);
    edCol = control(win, "EDIT", "", WS_BORDER | ES_NUMBER, 213, 456, 45, 24);
    control(win, "BUTTON", "Add product (uses Quantity)", 0, 12, 488, 246, 28, 5);
    stMsg = control(win, "STATIC", "Mouse wheel: zoom. Arrow keys: rotate (click the 3D view first).", 0, 12, 532, 246, 60);

    RECT rc; GetClientRect(win, &rc);
    view = CreateWindowA("gl", "", WS_CHILD | WS_VISIBLE | WS_DISABLED, 270, 0, rc.right - 270, rc.bottom, win, nullptr, inst, nullptr);
    dc = GetDC(view);
    PIXELFORMATDESCRIPTOR pf = {sizeof(pf), 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32};
    pf.cDepthBits = 24;
    SetPixelFormat(dc, ChoosePixelFormat(dc, &pf), &pf);
    wglMakeCurrent(dc, wglCreateContext(dc));
    SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    wglUseFontBitmapsA(dc, 0, 256, 1000); glListBase(1000);
    refreshLists();
    ShowWindow(win, SW_SHOWMAXIMIZED);

    MSG msg = {};
    while (msg.message != WM_QUIT) {
        if (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_LBUTTONDOWN && msg.hwnd == win) SetFocus(win);
            TranslateMessage(&msg); DispatchMessage(&msg);
        } else {
            if (playAt + 1 < frames.size()) {
                playAt += .06;
                if (playAt + 1 >= frames.size()) refreshLists();
            }
            draw();
            Sleep(16);
        }
    }
    return 0;
}
