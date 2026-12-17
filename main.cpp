
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <map>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <streambuf>
#include <SFML/Graphics.hpp>
using namespace std;

struct NullBuf : streambuf { int overflow(int c) override { return c; } };

string toLowerStr(string s)
{
    for (size_t i = 0; i < s.size(); i++) s[i] = tolower((unsigned char)s[i]);
    return s;
}
bool containsText(const string& text, const string& word)
{
    return toLowerStr(text).find(toLowerStr(word)) != string::npos;
}
string cleanDash(const string& s)
{
    string out;
    for (size_t i = 0; i < s.size();)
    {
        if (i + 2 < s.size() && (unsigned char)s[i] == 0xE2 &&
            (unsigned char)s[i + 1] == 0x88 && (unsigned char)s[i + 2] == 0x92)
        {
            out += '-'; i += 3;
        }
        else out += s[i++];
    }
    return out;
}

// ---------- Destination ----------
struct Destination
{
    int id = 0;
    string name, district, category;
    int budgetLow = 0, budgetMedium = 0, budgetHigh = 0;
    string bestSeason, interests;
    bool familyFriendly = false, accessibility = false;
    int recommendedDays = 0;
};

// ---------- Linked List ----------
struct Node { Destination data; Node* next; };

void addDestination(Node*& head, Destination destination)
{
    Node* newNode = new Node;
    newNode->data = destination;
    newNode->next = nullptr;
    if (head == nullptr) head = newNode;
    else
    {
        Node* temp = head;
        while (temp->next != nullptr) temp = temp->next;
        temp->next = newNode;
    }
}
int countDestinations(Node* head)
{
    int count = 0;
    for (Node* t = head; t != nullptr; t = t->next) count++;
    return count;
}
void deleteList(Node*& head)
{
    while (head != nullptr) { Node* t = head; head = head->next; delete t; }
}

// ---------- File handling ----------
int loadDestinations(Node*& head, const string& filename)
{
    ifstream file(filename);
    if (!file) return -1;
    string line;
    getline(file, line);
    int count = 0;
    while (getline(file, line))
    {
        if (line.size() >= 3 && (unsigned char)line[0] == 0xEF &&
            (unsigned char)line[1] == 0xBB && (unsigned char)line[2] == 0xBF)
            line = line.substr(3);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;

        stringstream ss(line);
        string f[12];
        int i = 0;
        while (i < 12 && getline(ss, f[i], ',')) i++;
        if (i < 12) continue;
        try
        {
            Destination d;
            d.id = stoi(f[0]);
            d.name = f[1];
            d.category = f[2];
            d.district = cleanDash(f[3]);
            d.budgetLow = stoi(f[4]);
            d.budgetMedium = stoi(f[5]);
            d.budgetHigh = stoi(f[6]);
            d.bestSeason = f[7];
            d.interests = f[8];
            d.familyFriendly = (toLowerStr(f[9]) == "yes");
            d.accessibility = (toLowerStr(f[10]) != "difficult");
            d.recommendedDays = stoi(f[11]);
            addDestination(head, d);
            count++;
        }
        catch (...) { continue; }
    }
    return count;
}

void saveSearchHistory(int budget, int days, string season, string interest)
{
    ofstream out("history.txt", ios::app);
    out << budget << "," << days << "," << season << "," << interest << "\n";
}

int loadFavorites(int favs[], int maxSize)
{
    ifstream in("favorites.txt");
    int count = 0, id;
    while (count < maxSize && in >> id)
    {
        bool dup = false;
        for (int i = 0; i < count; i++)
            if (favs[i] == id) dup = true;
        if (!dup) favs[count++] = id;
    }
    return count;
}

bool saveFavorite(int id)
{
    int favs[100];
    int n = loadFavorites(favs, 100);
    for (int i = 0; i < n; i++)
        if (favs[i] == id) return false;
    ofstream out("favorites.txt", ios::app);
    out << id << "\n";
    return true;
}

// ---------- Hash Table (linear probing) ----------
const int TABLE_SIZE = 101;
struct HashNode { int id; Node* destination; };

void initializeHashTable(HashNode table[])
{
    for (int i = 0; i < TABLE_SIZE; i++) { table[i].id = -1; table[i].destination = nullptr; }
}
int hashFunction(int id) { return id % TABLE_SIZE; }

void insertHash(HashNode table[], Node* destination)
{
    int id = destination->data.id;
    int index = hashFunction(id);
    while (table[index].id != -1) index = (index + 1) % TABLE_SIZE;
    table[index].id = id;
    table[index].destination = destination;
}
Node* searchHash(HashNode table[], int id)
{
    int index = hashFunction(id);
    int start = index;
    while (table[index].id != -1)
    {
        if (table[index].id == id) return table[index].destination;
        index = (index + 1) % TABLE_SIZE;
        if (index == start) break;
    }
    return nullptr;
}

// ---------- BST (by ID) ----------
struct BSTNode { Destination data; BSTNode* left; BSTNode* right; };

BSTNode* createBSTNode(Destination d)
{
    BSTNode* n = new BSTNode;
    n->data = d; n->left = nullptr; n->right = nullptr;
    return n;
}
BSTNode* insertBST(BSTNode* root, Destination d)
{
    if (root == nullptr) return createBSTNode(d);
    if (d.id < root->data.id) root->left = insertBST(root->left, d);
    else if (d.id > root->data.id) root->right = insertBST(root->right, d);
    return root;
}
BSTNode* searchBST(BSTNode* root, int id)
{
    if (root == nullptr || root->data.id == id) return root;
    if (id < root->data.id) return searchBST(root->left, id);
    return searchBST(root->right, id);
}
void deleteBST(BSTNode* root)
{
    if (root != nullptr) { deleteBST(root->left); deleteBST(root->right); delete root; }
}

// ---------- Graph (adjacency list) ----------
struct GraphNode { int destinationID; GraphNode* next; };

class Graph
{
private:
    static const int MAX_DESTINATIONS = 100;
    GraphNode* adjList[MAX_DESTINATIONS];
public:
    Graph() { for (int i = 0; i < MAX_DESTINATIONS; i++) adjList[i] = nullptr; }
    void addEdge(int source, int destination)
    {
        if (source < 0 || source >= MAX_DESTINATIONS ||
            destination < 0 || destination >= MAX_DESTINATIONS) return;
        GraphNode* n = new GraphNode;
        n->destinationID = destination;
        n->next = adjList[source];
        adjList[source] = n;
    }
    GraphNode* getConnections(int id)
    {
        if (id < 0 || id >= MAX_DESTINATIONS) return nullptr;
        return adjList[id];
    }
    ~Graph()
    {
        for (int i = 0; i < MAX_DESTINATIONS; i++)
        {
            GraphNode* t = adjList[i];
            while (t != nullptr) { GraphNode* nx = t->next; delete t; t = nx; }
        }
    }
};

void addRoad(Graph& g, int a, int b) { g.addEdge(a, b); g.addEdge(b, a); }

void buildGraph(Graph& graph, Node* head)
{
    for (Node* a = head; a != nullptr; a = a->next)
        for (Node* b = a->next; b != nullptr; b = b->next)
            if (a->data.district == b->data.district)
                addRoad(graph, a->data.id, b->data.id);
}

void BFS(Graph& graph, int start)
{
    const int MAX = 100;
    if (start < 0 || start >= MAX) return;
    bool visited[MAX] = { false };
    int queue[MAX];
    int front = 0, rear = 0;
    queue[rear++] = start;
    visited[start] = true;
    cout << "\n===== BFS TRAVERSAL =====\n";
    while (front < rear)
    {
        int current = queue[front++];
        cout << current << " ";
        for (GraphNode* t = graph.getConnections(current); t != nullptr; t = t->next)
        {
            int nx = t->destinationID;
            if (!visited[nx]) { visited[nx] = true; queue[rear++] = nx; }
        }
    }
    cout << endl;
}

void DFS(Graph& graph, int current, bool visited[])
{
    visited[current] = true;
    cout << current << " ";
    for (GraphNode* t = graph.getConnections(current); t != nullptr; t = t->next)
        if (!visited[t->destinationID]) DFS(graph, t->destinationID, visited);
}
void startDFS(Graph& graph, int start)
{
    if (start < 0 || start >= 100) return;
    bool visited[100] = { false };
    cout << "\n===== DFS TRAVERSAL =====\n";
    DFS(graph, start, visited);
    cout << endl;
}

void findRoute(Graph& graph, int start, int destination)
{
    const int MAX = 100;
    if (start < 0 || start >= MAX || destination < 0 || destination >= MAX)
    {
        cout << "\nInvalid destination ID.\n";
        return;
    }
    bool visited[MAX] = { false };
    int parent[MAX], queue[MAX];
    int front = 0, rear = 0;
    for (int i = 0; i < MAX; i++) parent[i] = -1;
    queue[rear++] = start;
    visited[start] = true;
    while (front < rear)
    {
        int current = queue[front++];
        if (current == destination) break;
        for (GraphNode* t = graph.getConnections(current); t != nullptr; t = t->next)
        {
            int nx = t->destinationID;
            if (!visited[nx]) { visited[nx] = true; parent[nx] = current; queue[rear++] = nx; }
        }
    }
    if (!visited[destination]) { cout << "\nNo route found.\n"; return; }
    int path[MAX], pathSize = 0;
    for (int cur = destination; cur != -1; cur = parent[cur]) path[pathSize++] = cur;
    cout << "\n===== SHORTEST ROUTE =====\n";
    for (int i = pathSize - 1; i >= 0; i--)
    {
        cout << path[i];
        if (i > 0) cout << " -> ";
    }
    cout << "\nTotal connections: " << pathSize - 1 << endl;
}

// ---------- Max Heap ----------
struct HeapNode { int destinationID; int score; };

class MaxHeap
{
private:
    static const int MAX_SIZE = 100;
    HeapNode heap[MAX_SIZE];
    int size;
    void swapNodes(int i, int j) { HeapNode t = heap[i]; heap[i] = heap[j]; heap[j] = t; }
    void heapifyUp(int index)
    {
        while (index > 0)
        {
            int parent = (index - 1) / 2;
            if (heap[index].score > heap[parent].score) { swapNodes(index, parent); index = parent; }
            else break;
        }
    }
    void heapifyDown(int index)
    {
        while (true)
        {
            int largest = index, left = 2 * index + 1, right = 2 * index + 2;
            if (left < size && heap[left].score > heap[largest].score) largest = left;
            if (right < size && heap[right].score > heap[largest].score) largest = right;
            if (largest != index) { swapNodes(index, largest); index = largest; }
            else break;
        }
    }
public:
    MaxHeap() { size = 0; }
    void insert(int id, int score)
    {
        if (size >= MAX_SIZE) return;
        heap[size].destinationID = id;
        heap[size].score = score;
        heapifyUp(size);
        size++;
    }
    HeapNode extractMax()
    {
        HeapNode empty = { -1, -1 };
        if (size == 0) return empty;
        HeapNode m = heap[0];
        heap[0] = heap[size - 1];
        size--;
        if (size > 0) heapifyDown(0);
        return m;
    }
    bool isEmpty() { return size == 0; }
};

// ---------- Recommendation logic ----------
int calculateScore(Destination d, int maxBudget, string season, string interest,
    bool familyRequired, bool accessibilityRequired, int tripDays)
{
    int score = 0;
    if (d.budgetLow <= maxBudget) score += 25;
    if (toLowerStr(season) == "any" || season.empty() ||
        containsText(d.bestSeason, season) || containsText(d.bestSeason, "all year"))
        score += 20;
    if (toLowerStr(interest) == "any" || interest.empty() || containsText(d.interests, interest))
        score += 20;
    if (!familyRequired || d.familyFriendly) score += 15;
    if (!accessibilityRequired || d.accessibility) score += 10;
    if (tripDays >= d.recommendedDays) score += 10;
    return score;
}

void generateRecommendations(Node* head, MaxHeap& rec, int maxBudget, string season,
    string interest, bool familyRequired, bool accessibilityRequired, int tripDays)
{
    for (Node* t = head; t != nullptr; t = t->next)
        if (t->data.budgetLow <= maxBudget)
            rec.insert(t->data.id, calculateScore(t->data, maxBudget, season, interest,
                familyRequired, accessibilityRequired, tripDays));
}

int getSortedRecommendations(MaxHeap& heap, HeapNode rec[], int maxSize)
{
    int count = 0;
    while (!heap.isEmpty() && count < maxSize) rec[count++] = heap.extractMax();
    return count;
}

void initializeSearchStructures(Node* head, BSTNode*& root, HashNode table[])
{
    root = nullptr;
    initializeHashTable(table);
    for (Node* t = head; t != nullptr; t = t->next)
    {
        root = insertBST(root, t->data);
        insertHash(table, t);
    }
}

// ==== GUI START ====
const sf::Color BG_TOP(10, 18, 36);
const sf::Color BG_BOTTOM(20, 38, 68);
const sf::Color PANEL_COLOR(22, 36, 60);
const sf::Color SHADOW_COLOR(6, 11, 24);
const sf::Color CARD_COLOR(32, 50, 82);
const sf::Color CHIP_OFF(38, 58, 92);
const sf::Color TEAL_COLOR(40, 190, 175);
const sf::Color GOLD_COLOR(255, 195, 90);
const sf::Color MUTED_COLOR(150, 172, 205);
const sf::Color WHITE_COLOR(245, 245, 245);

sf::Color lighten(sf::Color c, int amount)
{
    int r = c.r + amount; if (r > 255) r = 255;
    int g = c.g + amount; if (g > 255) g = 255;
    int b = c.b + amount; if (b > 255) b = 255;
    return sf::Color((uint8_t)r, (uint8_t)g, (uint8_t)b);
}

void drawGradient(sf::RenderWindow& window, float x, float y, float w, float h,
    sf::Color top, sf::Color bottom)
{
    sf::VertexArray va(sf::PrimitiveType::TriangleStrip, 4);
    va[0].position = { x, y };         va[0].color = top;
    va[1].position = { x + w, y };     va[1].color = top;
    va[2].position = { x, y + h };     va[2].color = bottom;
    va[3].position = { x + w, y + h }; va[3].color = bottom;
    window.draw(va);
}

void drawRounded(sf::RenderWindow& window, float x, float y, float w, float h,
    float r, sf::Color color)
{
    sf::RectangleShape horizontal({ w - 2 * r, h });
    horizontal.setPosition({ x + r, y });
    horizontal.setFillColor(color);
    window.draw(horizontal);

    sf::RectangleShape vertical({ w, h - 2 * r });
    vertical.setPosition({ x, y + r });
    vertical.setFillColor(color);
    window.draw(vertical);

    sf::CircleShape corner(r, 24);
    corner.setFillColor(color);
    corner.setPosition({ x, y }); window.draw(corner);
    corner.setPosition({ x + w - 2 * r, y }); window.draw(corner);
    corner.setPosition({ x, y + h - 2 * r }); window.draw(corner);
    corner.setPosition({ x + w - 2 * r, y + h - 2 * r }); window.draw(corner);
}

void drawRoundedBorder(sf::RenderWindow& window, float x, float y, float w, float h,
    float r, sf::Color fill, sf::Color border, float thickness)
{
    drawRounded(window, x, y, w, h, r, border);
    drawRounded(window, x + thickness, y + thickness, w - 2 * thickness, h - 2 * thickness,
        r - thickness, fill);
}

void drawCard(sf::RenderWindow& window, float x, float y, float w, float h,
    float r, sf::Color fill)
{
    drawRounded(window, x + 3, y + 5, w, h, r, SHADOW_COLOR);
    drawRounded(window, x, y, w, h, r, fill);
}

void drawGUIText(sf::RenderWindow& window, sf::Font& font, string message,
    float x, float y, int size, sf::Color color)
{
    sf::Text text(font, message, (unsigned int)size);
    text.setPosition({ x, y });
    text.setFillColor(color);
    window.draw(text);
}

void drawCenteredText(sf::RenderWindow& window, sf::Font& font, string message,
    sf::FloatRect area, int size, sf::Color color)
{
    sf::Text text(font, message, (unsigned int)size);
    sf::FloatRect b = text.getLocalBounds();
    text.setPosition({
        area.position.x + (area.size.x - b.size.x) / 2 - b.position.x,
        area.position.y + (area.size.y - b.size.y) / 2 - b.position.y });
    text.setFillColor(color);
    window.draw(text);
}

void drawChip(sf::RenderWindow& window, sf::Font& font, string label,
    sf::FloatRect area, bool selected, bool hover)
{
    sf::Color fill = selected ? TEAL_COLOR : CHIP_OFF;
    if (hover) fill = lighten(fill, 25);
    drawRounded(window, area.position.x, area.position.y, area.size.x, area.size.y,
        area.size.y / 2, fill);
    drawCenteredText(window, font, label, area, 14, selected ? BG_TOP : WHITE_COLOR);
}

void drawInputBox(sf::RenderWindow& window, sf::Font& font, string label,
    string value, sf::FloatRect area, bool selected)
{
    drawGUIText(window, font, label, area.position.x, area.position.y - 23, 15, GOLD_COLOR);
    drawRoundedBorder(window, area.position.x, area.position.y, area.size.x, area.size.y, 10,
        BG_TOP, selected ? GOLD_COLOR : TEAL_COLOR, selected ? 2.f : 1.f);
    string shown = value;
    if (selected) shown += "|";
    drawGUIText(window, font, shown, area.position.x + 14, area.position.y + 10, 17, WHITE_COLOR);
}

void drawSwitch(sf::RenderWindow& window, sf::Font& font, string label,
    sf::FloatRect area, bool on, bool hover)
{
    sf::Color fill = hover ? lighten(CHIP_OFF, 12) : CHIP_OFF;
    drawRounded(window, area.position.x, area.position.y, area.size.x, area.size.y, 12, fill);
    drawGUIText(window, font, label, area.position.x + 16, area.position.y + 11, 17, WHITE_COLOR);
    float trackX = area.position.x + area.size.x - 66;
    float trackY = area.position.y + 9;
    drawRounded(window, trackX, trackY, 50, 26, 13, on ? TEAL_COLOR : sf::Color(75, 90, 115));
    sf::CircleShape knob(10);
    knob.setFillColor(WHITE_COLOR);
    knob.setPosition({ on ? trackX + 28 : trackX + 4, trackY + 3 });
    window.draw(knob);
}

// score < 0 means "no score" (used for ID search), the match bar is hidden
void drawResultCard(sf::RenderWindow& window, sf::Font& font, Destination& d,
    int rank, int score, float x, float y, sf::Texture* tex)
{
    drawCard(window, x, y, 470, 92, 14, CARD_COLOR);
    float picX = x + 12, picY = y + 10, picW = 100, picH = 72;

    if (tex != nullptr)
    {
        sf::Vector2u size = tex->getSize();
        float ratio = picW / picH;
        float srcW = (float)size.x, srcH = (float)size.y;
        if (srcW / srcH > ratio) srcW = srcH * ratio;
        else                     srcH = srcW / ratio;
        int left = (int)((size.x - srcW) / 2);
        int top = (int)((size.y - srcH) / 2);
        sf::Sprite photo(*tex);
        photo.setTextureRect(sf::IntRect({ left, top }, { (int)srcW, (int)srcH }));
        photo.setScale({ picW / srcW, picH / srcH });
        photo.setPosition({ picX, picY });
        window.draw(photo);
    }
    else
    {
        drawRounded(window, picX, picY, picW, picH, 10, sf::Color(24, 70, 90));
        drawCenteredText(window, font, d.name.substr(0, 1),
            sf::FloatRect({ picX, picY }, { picW, picH }), 34, TEAL_COLOR);
    }

    sf::RectangleShape frame({ picW, picH });
    frame.setPosition({ picX, picY });
    frame.setFillColor(sf::Color::Transparent);
    frame.setOutlineColor(GOLD_COLOR);
    frame.setOutlineThickness(1);
    window.draw(frame);

    sf::CircleShape badge(13, 30);
    badge.setFillColor(GOLD_COLOR);
    badge.setPosition({ picX - 6, picY - 6 });
    window.draw(badge);
    drawCenteredText(window, font, to_string(rank),
        sf::FloatRect({ picX - 6, picY - 6 }, { 26, 26 }), 15, BG_TOP);

    float tx = x + 126;
    drawGUIText(window, font, d.name, tx, y + 8, 20, WHITE_COLOR);
    drawGUIText(window, font, d.category + "  |  " + d.district, tx, y + 36, 13, MUTED_COLOR);

    string season = d.bestSeason;
    if (season.size() > 22) season = season.substr(0, 22);
    drawGUIText(window, font,
        "From PKR " + to_string(d.budgetLow) + "  |  " +
        to_string(d.recommendedDays) + " day(s)  |  " + season,
        tx, y + 55, 12, TEAL_COLOR);

    if (score >= 0)
    {
        drawRounded(window, tx, y + 77, 200, 7, 3, sf::Color(20, 32, 54));
        float fill = 200.f * score / 100.f;
        if (fill < 8) fill = 8;
        drawRounded(window, tx, y + 77, fill, 7, 3, TEAL_COLOR);
        drawGUIText(window, font, to_string(score) + "% match", tx + 212, y + 69, 13, GOLD_COLOR);
    }

    if (d.familyFriendly)
        drawGUIText(window, font, "Family", x + 410, y + 10, 12, TEAL_COLOR);
    if (d.accessibility)
        drawGUIText(window, font, "Accessible", x + 395, y + 28, 12, TEAL_COLOR);
}

void runTouristGUI(Node* head, HashNode table[], BSTNode* root, Graph& graph)
{
    sf::RenderWindow window(sf::VideoMode({ 1100, 750 }), "Pakistan Tourist Recommendation System");
    window.setFramerateLimit(60);

    sf::Font font;
    if (!font.openFromFile("arial.ttf") && !font.openFromFile("C:/Windows/Fonts/arial.ttf"))
    {
        cout << "Font file arial.ttf not found!\n";
        return;
    }

    static NullBuf nullBuf;
    sf::err().rdbuf(&nullBuf);     // hide SFML "Failed to load image" messages

    map<int, sf::Texture> photos;
    map<int, bool> hasPhoto;
    ofstream missingLog("missing_photos.txt");   // list of IDs with no photo
    for (Node* n = head; n != nullptr; n = n->next)
    {
        int id = n->data.id;
        string base = "images/" + to_string(id);
        hasPhoto[id] = false;
        const char* exts[3] = { ".jpg", ".png", ".jpeg" };
        for (int e = 0; e < 3 && !hasPhoto[id]; e++)
            if (filesystem::exists(base + exts[e]))
                hasPhoto[id] = photos[id].loadFromFile(base + exts[e]);
        if (hasPhoto[id]) photos[id].setSmooth(true);
        else missingLog << id << "  " << n->data.name << "\n";
    }

    const string seasons[5] = { "Any", "Summer", "Winter", "Spring", "Autumn" };
    const string interests[8] = { "Any", "Nature", "Adventure", "Trekking",
                                  "History", "Culture", "Beach", "Photography" };

    string budget = "30000", tripDays = "3", season = "Any", interest = "Any";
    bool familyRequired = false, accessibilityRequired = false;
    int selectedField = -1;   // 0 = budget, 1 = days, 2 = ID

    HeapNode results[100];
    int resultCount = 0;
    bool showResults = false;

    string idText = "", statusMsg = "";
    Node* foundNode = nullptr;
    bool idSearched = false;

    bool showFavs = false;
    int favs[100];
    int favCount = 0;

    sf::FloatRect budgetRect({ 65, 205 }, { 215, 42 });
    sf::FloatRect daysRect({ 290, 205 }, { 215, 42 });
    sf::FloatRect familyRect({ 65, 465 }, { 440, 44 });
    sf::FloatRect accessRect({ 65, 517 }, { 440, 44 });
    sf::FloatRect buttonRect({ 65, 590 }, { 440, 56 });
    sf::FloatRect idRect({ 800, 45 }, { 150, 38 });
    sf::FloatRect idBtn({ 960, 45 }, { 100, 38 });
    sf::FloatRect favBtn({ 575, 640 }, { 200, 38 });
    sf::FloatRect favListBtn({ 640, 45 }, { 140, 38 });

    auto seasonRect = [](int i) {
        return sf::FloatRect({ 65.f + i * 92.f, 285.f }, { 84.f, 34.f });
        };
    auto interestRect = [](int i) {
        return sf::FloatRect({ 65.f + (i % 4) * 116.f, 365.f + (i / 4) * 44.f }, { 108.f, 34.f });
        };

    auto runSearch = [&]()
        {
            if (budget.empty() || tripDays.empty()) return;
            MaxHeap heap;
            generateRecommendations(head, heap, stoi(budget), season, interest,
                familyRequired, accessibilityRequired, stoi(tripDays));
            resultCount = getSortedRecommendations(heap, results, 100);
            showResults = true;
            idSearched = false;
            showFavs = false;
            statusMsg = "";
            saveSearchHistory(stoi(budget), stoi(tripDays), season, interest);
        };

    auto runIdSearch = [&]()
        {
            if (idText.empty()) return;
            int id = stoi(idText);
            foundNode = searchHash(table, id);          // O(1) average
            if (foundNode == nullptr)
            {
                BSTNode* b = searchBST(root, id);       // O(log n) average
                if (b != nullptr) foundNode = searchHash(table, b->data.id);
            }
            idSearched = true;
            showFavs = false;
            statusMsg = "";
            if (foundNode != nullptr)
            {
                BFS(graph, id);
                startDFS(graph, id);
            }
        };

    while (window.isOpen())
    {
        while (auto event = window.pollEvent())
        {
            if (event->is<sf::Event::Closed>()) window.close();

            if (const auto* m = event->getIf<sf::Event::MouseButtonPressed>())
            {
                if (m->button == sf::Mouse::Button::Left)
                {
                    sf::Vector2f p((float)m->position.x, (float)m->position.y);
                    selectedField = -1;

                    if (budgetRect.contains(p)) selectedField = 0;
                    else if (daysRect.contains(p)) selectedField = 1;
                    else if (idRect.contains(p)) selectedField = 2;
                    else if (idBtn.contains(p)) runIdSearch();
                    else if (favListBtn.contains(p))
                    {
                        favCount = loadFavorites(favs, 100);
                        showFavs = true;
                    }
                    else if (familyRect.contains(p)) familyRequired = !familyRequired;
                    else if (accessRect.contains(p)) accessibilityRequired = !accessibilityRequired;
                    else if (buttonRect.contains(p)) runSearch();
                    else if (!showFavs && idSearched && foundNode != nullptr && favBtn.contains(p))
                    {
                        if (saveFavorite(foundNode->data.id))
                            statusMsg = "Saved to favorites.txt";
                        else
                            statusMsg = "Already in favorites";
                    }

                    for (int i = 0; i < 5; i++)
                        if (seasonRect(i).contains(p)) season = seasons[i];
                    for (int i = 0; i < 8; i++)
                        if (interestRect(i).contains(p)) interest = interests[i];
                }
            }

            if (const auto* te = event->getIf<sf::Event::TextEntered>())
            {
                uint32_t u = te->unicode;
                if (u == 13)
                {
                    if (selectedField == 2) runIdSearch();
                    else runSearch();
                }
                else if (selectedField == 2)
                {
                    if (u == 8 && !idText.empty()) idText.pop_back();
                    else if (u >= '0' && u <= '9' && idText.length() < 3) idText += (char)u;
                }
                else if (selectedField == 0 || selectedField == 1)
                {
                    string& field = (selectedField == 0) ? budget : tripDays;
                    size_t maxLen = (selectedField == 0) ? 9 : 2;
                    if (u == 8 && !field.empty()) field.pop_back();
                    else if (u >= '0' && u <= '9' && field.length() < maxLen) field += (char)u;
                }
            }
        }

        sf::Vector2i mp = sf::Mouse::getPosition(window);
        sf::Vector2f mouse((float)mp.x, (float)mp.y);

        // ---------- Draw ----------
        drawGradient(window, 0, 0, 1100, 750, BG_TOP, BG_BOTTOM);
        drawGradient(window, 0, 0, 1100, 100, sf::Color(18, 52, 78), sf::Color(14, 30, 56));
        sf::RectangleShape line({ 1100, 3 });
        line.setPosition({ 0, 100 });
        line.setFillColor(GOLD_COLOR);
        window.draw(line);

        sf::CircleShape logo1(28, 40); logo1.setFillColor(GOLD_COLOR); logo1.setPosition({ 40, 22 });
        sf::CircleShape logo2(21, 40); logo2.setFillColor(BG_TOP);     logo2.setPosition({ 47, 29 });
        sf::CircleShape logo3(10, 40); logo3.setFillColor(TEAL_COLOR); logo3.setPosition({ 58, 40 });
        window.draw(logo1); window.draw(logo2); window.draw(logo3);

        drawGUIText(window, font, "PAKISTAN", 115, 16, 34, GOLD_COLOR);
        drawGUIText(window, font, "Tourist Recommendation System", 117, 58, 20, TEAL_COLOR);

        // My favorites button
        drawRounded(window, 640, 45, 140, 38, 12,
            favListBtn.contains(mouse) ? lighten(GOLD_COLOR, 20) : GOLD_COLOR);
        drawCenteredText(window, font, "MY FAVORITES", favListBtn, 15, BG_TOP);

        // ID search
        drawInputBox(window, font, "Search by ID", idText, idRect, selectedField == 2);
        drawRounded(window, 960, 45, 100, 38, 12,
            idBtn.contains(mouse) ? lighten(TEAL_COLOR, 30) : TEAL_COLOR);
        drawCenteredText(window, font, "FIND", idBtn, 16, BG_TOP);

        // Left panel
        drawCard(window, 35, 125, 500, 565, 18, PANEL_COLOR);
        drawGUIText(window, font, "PLAN YOUR TRIP", 65, 140, 22, GOLD_COLOR);
        drawInputBox(window, font, "Maximum Budget (PKR)", budget, budgetRect, selectedField == 0);
        drawInputBox(window, font, "Trip Days", tripDays, daysRect, selectedField == 1);

        drawGUIText(window, font, "Preferred Season", 65, 262, 15, GOLD_COLOR);
        for (int i = 0; i < 5; i++)
            drawChip(window, font, seasons[i], seasonRect(i), season == seasons[i],
                seasonRect(i).contains(mouse));

        drawGUIText(window, font, "Your Interest", 65, 340, 15, GOLD_COLOR);
        for (int i = 0; i < 8; i++)
            drawChip(window, font, interests[i], interestRect(i), interest == interests[i],
                interestRect(i).contains(mouse));

        drawSwitch(window, font, "Family friendly", familyRect, familyRequired, familyRect.contains(mouse));
        drawSwitch(window, font, "Accessibility needed", accessRect, accessibilityRequired,
            accessRect.contains(mouse));

        bool overButton = buttonRect.contains(mouse);
        drawRounded(window, 65, 595, 440, 56, 28, SHADOW_COLOR);
        drawRounded(window, 65, 590, 440, 56, 28, overButton ? lighten(TEAL_COLOR, 30) : TEAL_COLOR);
        drawCenteredText(window, font, "FIND DESTINATIONS", buttonRect, 20, BG_TOP);

        // Right panel
        drawCard(window, 555, 125, 510, 565, 18, PANEL_COLOR);

        if (showFavs)
        {
            drawGUIText(window, font, "MY FAVORITES", 580, 140, 22, TEAL_COLOR);
            if (favCount == 0)
                drawGUIText(window, font, "No favorites saved yet.", 580, 200, 18, WHITE_COLOR);
            for (int i = 0; i < favCount && i < 14; i++)
            {
                Node* n = searchHash(table, favs[i]);   // hash table lookup
                if (n != nullptr)
                    drawGUIText(window, font,
                        to_string(n->data.id) + ". " + n->data.name + "  (" + n->data.district + ")",
                        595, 190 + i * 32.f, 16, WHITE_COLOR);
            }
        }
        else if (idSearched)
        {
            drawGUIText(window, font, "DESTINATION DETAILS", 580, 140, 22, TEAL_COLOR);
            if (foundNode != nullptr)
            {
                int id = foundNode->data.id;
                drawResultCard(window, font, foundNode->data, id, -1, 575.f, 195.f,
                    hasPhoto[id] ? &photos[id] : nullptr);

                string inter = foundNode->data.interests;
                if (inter.size() > 55) inter = inter.substr(0, 55);
                drawGUIText(window, font, "Interests: " + inter, 580, 300, 13, MUTED_COLOR);

                drawGUIText(window, font, "Nearby (same region):", 580, 335, 16, GOLD_COLOR);
                int shown = 0;
                for (GraphNode* g = graph.getConnections(id); g != nullptr && shown < 8; g = g->next)
                {
                    Node* nb = searchHash(table, g->destinationID);
                    if (nb != nullptr)
                    {
                        drawGUIText(window, font, to_string(nb->data.id) + ". " + nb->data.name,
                            595, 365 + shown * 26.f, 15, WHITE_COLOR);
                        shown++;
                    }
                }
                if (shown == 0) drawGUIText(window, font, "None", 595, 365, 15, MUTED_COLOR);

                drawRounded(window, 575, 640, 200, 38, 12,
                    favBtn.contains(mouse) ? lighten(GOLD_COLOR, 20) : GOLD_COLOR);
                drawCenteredText(window, font, "SAVE FAVORITE", favBtn, 15, BG_TOP);
                drawGUIText(window, font, statusMsg, 790, 650, 14, TEAL_COLOR);
            }
            else
                drawGUIText(window, font, "No destination with that ID.", 580, 200, 18, WHITE_COLOR);
        }
        else
        {
            drawGUIText(window, font, "RECOMMENDED FOR YOU", 580, 140, 22, TEAL_COLOR);
            if (showResults && resultCount > 0)
            {
                int shown = resultCount > 5 ? 5 : resultCount;
                drawGUIText(window, font,
                    "Top " + to_string(shown) + " of " + to_string(resultCount) + " matches",
                    580, 170, 13, MUTED_COLOR);
                for (int i = 0; i < shown; i++)
                {
                    Node* n = searchHash(table, results[i].destinationID);
                    if (n != nullptr)
                    {
                        int id = n->data.id;
                        drawResultCard(window, font, n->data, i + 1, results[i].score,
                            575.f, 195.f + i * 99.f, hasPhoto[id] ? &photos[id] : nullptr);
                    }
                }
            }
            else if (showResults)
            {
                drawGUIText(window, font, "No destinations match your budget.", 580, 200, 18, WHITE_COLOR);
                drawGUIText(window, font, "Try increasing it.", 580, 230, 16, MUTED_COLOR);
            }
            else
            {
                drawGUIText(window, font, "Choose your preferences, then press", 580, 200, 17, WHITE_COLOR);
                drawGUIText(window, font, "FIND DESTINATIONS (or Enter).", 580, 228, 17, WHITE_COLOR);
            }
        }

        drawCenteredText(window, font, "Explore Pakistan - Discover Your Next Journey",
            sf::FloatRect({ 0, 705 }, { 1100, 30 }), 15, MUTED_COLOR);
        window.display();
    }
}
// ==== GUI END ====

int main()
{
    Node* head = nullptr;
    BSTNode* root = nullptr;
    HashNode hashTable[TABLE_SIZE];

    int total = loadDestinations(head, "Pakistan_Tourist_Destinations_Updated.csv");
    if (total <= 0)
    {
        cout << "Could not load Pakistan_Tourist_Destinations_Updated.csv "
            "(keep it in the same folder as the program).\n";
        return 1;
    }

    initializeSearchStructures(head, root, hashTable);
    Graph graph;
    buildGraph(graph, head);

    cout << "Loaded " << countDestinations(head) << " destinations.\n";
    runTouristGUI(head, hashTable, root, graph);

    deleteList(head);
    deleteBST(root);
    return 0;
}