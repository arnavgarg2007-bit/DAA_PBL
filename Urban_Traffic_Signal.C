#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <float.h>
#include <math.h>
#include <errno.h>

#define MAX_NODES 30
#define MAX_ROADS 100
#define INF DBL_MAX

#define ID_FROM 101
#define ID_TO 102
#define ID_DISTANCE 103
#define ID_TRAFFIC 104
#define ID_ADD 105
#define ID_UPDATE 106
#define ID_SOURCE 107
#define ID_DEST 108
#define ID_ROUTE 109
#define ID_BFS 110
#define ID_DFS 111
#define ID_ROADS 112
#define ID_CONGESTION 113
#define ID_SIGNALS 114
#define ID_DEMO 115
#define ID_CLEAR 116
#define ID_ANALYSIS 117
#define ID_OUTPUT 118
#define ID_STATUS 119
#define ID_CLOSURE 120
#define ID_EMERGENCY 121
#define ID_ALTERNATIVE 122
#define ID_STATS 123

typedef struct {
    char name[20];
} Junction;

typedef struct {
    int from, to;
    double distance;
    int traffic;
    int closed;
} Road;

typedef struct {
    Junction junctions[MAX_NODES];
    Road roads[MAX_ROADS];
    int nodeCount, roadCount;
} Network;

Network graph;

HWND hFrom, hTo, hDistance, hTraffic;
HWND hSource, hDest, hOutput, hStatus;
HFONT hFont;

const char *trafficNames[] = {"Low", "Medium", "High"};
const double multiplier[] = {1.0, 1.5, 2.5};
const int signalTime[] = {20, 35, 50};

/* Display output */
void Output(const char *text)
{
    int length = GetWindowTextLengthA(hOutput);
    SendMessageA(hOutput, EM_SETSEL, length, length);
    SendMessageA(hOutput, EM_REPLACESEL, FALSE, (LPARAM)text);
    SendMessageA(hOutput, EM_REPLACESEL, FALSE, (LPARAM)"\r\n");
}

void ClearOutput(void)
{
    SetWindowTextA(hOutput, "");
}

void Status(const char *text)
{
    SetWindowTextA(hStatus, text);
}

/* Create GUI controls */
HWND Control(HWND parent, const char *type,
             const char *text, DWORD style,
             int x, int y, int w, int h, int id)
{
    HWND control = CreateWindowExA(
        0, type, text, WS_CHILD | WS_VISIBLE | style,
        x, y, w, h, parent, (HMENU)(INT_PTR)id,
        GetModuleHandleA(NULL), NULL
    );

    if (control && hFont)
        SendMessageA(control, WM_SETFONT, (WPARAM)hFont, TRUE);

    return control;
}

void Label(HWND parent, const char *text,
           int x, int y, int w, int h)
{
    Control(parent, "STATIC", text, 0, x, y, w, h, 0);
}

void Button(HWND parent, const char *text,
            int x, int y, int w, int h, int id)
{
    Control(parent, "BUTTON", text, BS_PUSHBUTTON,
            x, y, w, h, id);
}

/* Read junction name */
void ReadName(HWND control, char *name, int size)
{
    GetWindowTextA(control, name, size);
    name[size - 1] = '\0';

    while (*name && isspace((unsigned char)*name))
        memmove(name, name + 1, strlen(name));

    int len = (int)strlen(name);

    while (len > 0 && isspace((unsigned char)name[len - 1]))
        name[--len] = '\0';

    for (int i = 0; name[i]; i++)
        name[i] = (char)toupper((unsigned char)name[i]);
}

/* Find junction */
int FindNode(const char *name)
{
    for (int i = 0; i < graph.nodeCount; i++)
        if (strcmp(graph.junctions[i].name, name) == 0)
            return i;

    return -1;
}

/* Add junction */
int AddNode(const char *name)
{
    int found = FindNode(name);

    if (found != -1)
        return found;

    if (graph.nodeCount >= MAX_NODES)
        return -1;

    strncpy(graph.junctions[graph.nodeCount].name,
            name, 19);
    graph.junctions[graph.nodeCount].name[19] = '\0';

    return graph.nodeCount++;
}

/* Calculate weighted road cost */
double RoadCost(Road *r)
{
    return r->distance * multiplier[r->traffic];
}

/* Find road between two junctions */
int FindRoad(int a, int b)
{
    for (int i = 0; i < graph.roadCount; i++) {
        Road *r = &graph.roads[i];

        if ((r->from == a && r->to == b) ||
            (r->from == b && r->to == a))
            return i;
    }

    return -1;
}

/* Add road */
int AddRoadData(const char *from, const char *to,
                double distance, int traffic)
{
    if (!from[0] || !to[0] || strcmp(from, to) == 0 ||
        !isfinite(distance) || distance <= 0 ||
        traffic < 0 || traffic > 2 ||
        graph.roadCount >= MAX_ROADS)
        return 0;

    int a = FindNode(from);
    int b = FindNode(to);

    if (a == -1 && graph.nodeCount >= MAX_NODES)
        return 0;

    if (b == -1 && graph.nodeCount + (a == -1) >= MAX_NODES)
        return 0;

    if (a == -1) a = AddNode(from);
    if (b == -1) b = AddNode(to);

    if (a == -1 || b == -1 || FindRoad(a, b) != -1)
        return 0;

    graph.roads[graph.roadCount++] =
        (Road){a, b, distance, traffic, 0};

    return 1;
}

/* Add road through GUI */
void AddRoadFromForm(void)
{
    char from[20], to[20], text[64], *end;
    double distance;
    int traffic;

    ReadName(hFrom, from, sizeof(from));
    ReadName(hTo, to, sizeof(to));
    GetWindowTextA(hDistance, text, sizeof(text));

    errno = 0;
    distance = strtod(text, &end);

    while (*end && isspace((unsigned char)*end))
        end++;

    if (text[0] == '\0' || end == text || *end || errno == ERANGE ||
        !isfinite(distance) || distance <= 0) {
        MessageBoxA(NULL, "Enter a valid positive distance.",
                    "Invalid Distance", MB_OK | MB_ICONWARNING);
        return;
    }

    traffic = (int)SendMessageA(hTraffic, CB_GETCURSEL, 0, 0);
    if (traffic < 0) traffic = 0;

    if (!AddRoadData(from, to, distance, traffic)) {
        MessageBoxA(NULL, "Could not add road. Check inputs or duplicates.",
                    "Error", MB_OK | MB_ICONWARNING);
        return;
    }

    ViewRoads();
    Status("Road added successfully.");
}

/* Update traffic on an existing road */
void UpdateTraffic(void)
{
    char from[20], to[20], line[200];
    int a, b, road, traffic;

    ReadName(hFrom, from, sizeof(from));
    ReadName(hTo, to, sizeof(to));

    a = FindNode(from);
    b = FindNode(to);

    if (a == -1 || b == -1 || (road = FindRoad(a, b)) == -1) {
        MessageBoxA(NULL, "Enter an existing road's two junctions.",
                    "Road Not Found", MB_OK | MB_ICONWARNING);
        return;
    }

    traffic = (int)SendMessageA(hTraffic, CB_GETCURSEL, 0, 0);
    if (traffic < 0) traffic = 0;

    graph.roads[road].traffic = traffic;

    snprintf(line, sizeof(line), "Traffic on %s - %s updated to %s.",
             from, to, trafficNames[traffic]);

    ViewRoads();
    Status(line);
}

/* Display all roads */
void ViewRoads(void)
{
    char line[256];

    ClearOutput();
    Output("========== ROAD NETWORK ==========");

    if (graph.roadCount == 0) {
        Output("No roads available.");
        return;
    }

    for (int i = 0; i < graph.roadCount; i++) {
        Road *r = &graph.roads[i];

        snprintf(line, sizeof(line),
            "%s <-> %s | Distance: %.2f | Traffic: %s | Cost: %.2f | %s",
            graph.junctions[r->from].name,
            graph.junctions[r->to].name,
            r->distance, trafficNames[r->traffic], RoadCost(r),
            r->closed ? "CLOSED" : "OPEN");

        Output(line);
    }

    snprintf(line, sizeof(line), "Junctions: %d | Roads: %d",
             graph.nodeCount, graph.roadCount);
    Output(line);

    Status("Road network displayed.");
}

/* Dijkstra: mode 0 = traffic-weighted cost, mode 1 = distance only.
   skipPath/skipLength can exclude roads from a previously found route. */
void DijkstraMode(int source, int destination, int path[], int *length,
                  double *cost, int mode, int skipPath[], int skipLength)
{
    double dist[MAX_NODES];
    int previous[MAX_NODES], visited[MAX_NODES] = {0};
    *length = 0;
    *cost = INF;
    for (int i = 0; i < graph.nodeCount; i++) {
        dist[i] = INF;
        previous[i] = -1;
    }
    dist[source] = 0;
    for (int step = 0; step < graph.nodeCount; step++) {
        int current = -1;
        double minimum = INF;
        for (int i = 0; i < graph.nodeCount; i++)
            if (!visited[i] && dist[i] < minimum) {
                minimum = dist[i]; current = i;
            }
        if (current == -1) break;
        if (current == destination) break;
        visited[current] = 1;
        for (int i = 0; i < graph.roadCount; i++) {
            Road *r = &graph.roads[i];
            int next = -1, skip = 0;
            if (r->closed) continue;
            if (r->from == current) next = r->to;
            else if (r->to == current) next = r->from;
            if (next == -1 || visited[next]) continue;
            for (int k = 0; k < skipLength - 1; k++)
                if ((skipPath[k] == current && skipPath[k+1] == next) ||
                    (skipPath[k] == next && skipPath[k+1] == current))
                    skip = 1;
            if (skip) continue;
            double edgeCost = (mode == 1) ? r->distance : RoadCost(r);
            if (dist[current] + edgeCost < dist[next]) {
                dist[next] = dist[current] + edgeCost;
                previous[next] = current;
            }
        }
    }
    if (dist[destination] == INF) return;
    int reverse[MAX_NODES], count = 0, current = destination;
    while (current != -1 && count < MAX_NODES) {
        reverse[count++] = current;
        if (current == source) break;
        current = previous[current];
    }
    if (count == 0 || reverse[count-1] != source) return;
    for (int i = count-1; i >= 0; i--) path[(*length)++] = reverse[i];
    *cost = dist[destination];
}

void Dijkstra(int source, int destination, int path[], int *length, double *cost)
{
    DijkstraMode(source, destination, path, length, cost, 0, NULL, 0);
}

/* Display shortest route */
void FindRoute(void)
{
    char sourceName[20], destName[20], line[512];
    int source, destination, path[MAX_NODES], length;
    double cost;

    ReadName(hSource, sourceName, sizeof(sourceName));
    ReadName(hDest, destName, sizeof(destName));

    source = FindNode(sourceName);
    destination = FindNode(destName);

    if (source == -1 || destination == -1) {
        MessageBoxA(NULL, "Enter valid junction names.",
                    "Invalid Junction", MB_OK | MB_ICONWARNING);
        return;
    }

    Dijkstra(source, destination, path, &length, &cost);

    ClearOutput();
    Output("========== DIJKSTRA SHORTEST ROUTE ==========");

    if (length == 0) {
        Output("No route exists.");
        return;
    }

    strcpy(line, "Route: ");

    for (int i = 0; i < length; i++) {
        if (i > 0) strcat(line, " -> ");
        strcat(line, graph.junctions[path[i]].name);
    }

    Output(line);

    snprintf(line, sizeof(line), "Total weighted cost: %.2f", cost);
    Output(line);
    Output("Dijkstra Time: O(V^2 + E)");
    Status("Shortest route calculated.");
}

/* BFS traversal */
void BFS(int start)
{
    int visited[MAX_NODES] = {0};
    int queue[MAX_NODES], front = 0, rear = 0;
    char line[1024] = "BFS Traversal: ";

    visited[start] = 1;
    queue[rear++] = start;

    while (front < rear) {
        int current = queue[front++];

        if (strlen(line) > 15) strcat(line, " -> ");
        strcat(line, graph.junctions[current].name);

        for (int i = 0; i < graph.roadCount; i++) {
            Road *r = &graph.roads[i];
            int next = -1;

            if (r->from == current) next = r->to;
            else if (r->to == current) next = r->from;

            if (next != -1 && !visited[next]) {
                visited[next] = 1;
                queue[rear++] = next;
            }
        }
    }

    Output(line);
    Output("BFS Time: O(V * E) with edge-array scanning");
}

/* DFS traversal */
void DFSVisit(int current, int visited[], char line[])
{
    visited[current] = 1;

    if (strlen(line) > 15) strcat(line, " -> ");
    strcat(line, graph.junctions[current].name);

    for (int i = 0; i < graph.roadCount; i++) {
        Road *r = &graph.roads[i];
        int next = -1;

        if (r->from == current) next = r->to;
        else if (r->to == current) next = r->from;

        if (next != -1 && !visited[next])
            DFSVisit(next, visited, line);
    }
}

/* Start DFS */
void DFS(void)
{
    char sourceName[20];
    char line[1024] = "DFS Traversal: ";
    int start, visited[MAX_NODES] = {0};

    ReadName(hSource, sourceName, sizeof(sourceName));
    start = FindNode(sourceName);

    if (start == -1) {
        MessageBoxA(NULL, "Enter a valid starting junction.",
                    "Invalid Junction", MB_OK | MB_ICONWARNING);
        return;
    }

    DFSVisit(start, visited, line);
    Output(line);
    Output("DFS Time: O(V * E) with edge-array scanning");
}

/* Start BFS */
void StartBFS(void)
{
    char sourceName[20];
    int start;

    ReadName(hSource, sourceName, sizeof(sourceName));
    start = FindNode(sourceName);

    if (start == -1) {
        MessageBoxA(NULL, "Enter a valid starting junction.",
                    "Invalid Junction", MB_OK | MB_ICONWARNING);
        return;
    }

    ClearOutput();
    Output("========== BREADTH FIRST SEARCH ==========");
    BFS(start);
    Status("BFS completed.");
}

/* Start DFS */
void StartDFS(void)
{
    ClearOutput();
    Output("========== DEPTH FIRST SEARCH ==========");
    DFS();
    Status("DFS completed.");
}

/* Congestion report using Selection Sort */
void CongestionReport(void)
{
    int order[MAX_ROADS];
    char line[256];

    ClearOutput();
    Output("========== CONGESTION REPORT ==========");

    if (graph.roadCount == 0) {
        Output("No roads available.");
        return;
    }

    for (int i = 0; i < graph.roadCount; i++)
        order[i] = i;

    for (int i = 0; i < graph.roadCount - 1; i++) {
        int highest = i;

        for (int j = i + 1; j < graph.roadCount; j++)
            if (graph.roads[order[j]].traffic >
                graph.roads[order[highest]].traffic)
                highest = j;

        int temp = order[i];
        order[i] = order[highest];
        order[highest] = temp;
    }

    for (int i = 0; i < graph.roadCount; i++) {
        Road *r = &graph.roads[order[i]];

        snprintf(line, sizeof(line), "%s - %s | %s traffic",
            graph.junctions[r->from].name,
            graph.junctions[r->to].name,
            trafficNames[r->traffic]);

        Output(line);
    }

    Output("Selection Sort Time: O(E^2)");
    Status("Congestion report generated.");
}

/* Signal suggestions */
void SignalSuggestions(void)
{
    int busiest[MAX_NODES];
    char line[256];

    for (int i = 0; i < graph.nodeCount; i++)
        busiest[i] = -1;

    for (int i = 0; i < graph.roadCount; i++) {
        Road *r = &graph.roads[i];

        if (r->traffic > busiest[r->from])
            busiest[r->from] = r->traffic;

        if (r->traffic > busiest[r->to])
            busiest[r->to] = r->traffic;
    }

    ClearOutput();
    Output("========== SIGNAL SUGGESTIONS ==========");

    for (int i = 0; i < graph.nodeCount; i++) {
        if (busiest[i] >= 0) {
            snprintf(line, sizeof(line),
                "Junction %s | %s | Green: %d seconds",
                graph.junctions[i].name,
                trafficNames[busiest[i]],
                signalTime[busiest[i]]);

            Output(line);
        }
    }

    Output("Timings are illustrative recommendations.");
    Status("Signal suggestions generated.");
}

/* Toggle a road between open and closed using From and To fields. */
void ToggleRoadClosure(void)
{
    char from[20], to[20], line[200];
    int a, b, road;
    ReadName(hFrom, from, sizeof(from)); ReadName(hTo, to, sizeof(to));
    a = FindNode(from); b = FindNode(to);
    road = (a < 0 || b < 0) ? -1 : FindRoad(a, b);
    if (road < 0) {
        MessageBoxA(NULL, "Enter an existing road in the From and To fields.",
                    "Road Not Found", MB_OK | MB_ICONWARNING); return;
    }
    graph.roads[road].closed = !graph.roads[road].closed;
    snprintf(line, sizeof(line), "Road %s - %s is now %s.", from, to,
             graph.roads[road].closed ? "CLOSED" : "OPEN");
    ViewRoads(); Status(line);
}

/* Emergency route minimizes physical distance and ignores closed roads. */
void EmergencyRoute(void)
{
    char src[20], dst[20], line[512];
    int a, b, path[MAX_NODES], len = 0; double cost;
    ReadName(hSource, src, sizeof(src)); ReadName(hDest, dst, sizeof(dst));
    a = FindNode(src); b = FindNode(dst);
    if (a < 0 || b < 0) {
        MessageBoxA(NULL, "Enter valid source and destination junctions.",
                    "Invalid Junction", MB_OK | MB_ICONWARNING); return;
    }
    DijkstraMode(a, b, path, &len, &cost, 1, NULL, 0);
    ClearOutput(); Output("========== EMERGENCY VEHICLE ROUTE ==========");
    if (!len) { Output("No open route is available."); return; }
    strcpy(line, "Route: ");
    for (int i = 0; i < len; i++) {
        if (i) strcat(line, " -> ");
        strcat(line, graph.junctions[path[i]].name);
    }
    Output(line);
    snprintf(line, sizeof(line), "Total distance: %.2f", cost); Output(line);
    Output("Uses distance-only Dijkstra and avoids closed roads.");
    Status("Emergency route calculated.");
}

/* Find an alternative by excluding every road in the primary route. */
void AlternativeRoute(void)
{
    char src[20], dst[20], line[512];
    int a, b, first[MAX_NODES], second[MAX_NODES], n1 = 0, n2 = 0;
    double c1, c2;
    ReadName(hSource, src, sizeof(src)); ReadName(hDest, dst, sizeof(dst));
    a = FindNode(src); b = FindNode(dst);
    if (a < 0 || b < 0) {
        MessageBoxA(NULL, "Enter valid source and destination junctions.",
                    "Invalid Junction", MB_OK | MB_ICONWARNING); return;
    }
    DijkstraMode(a, b, first, &n1, &c1, 0, NULL, 0);
    ClearOutput(); Output("========== ALTERNATIVE ROUTE ==========");
    if (!n1) { Output("No primary route exists."); return; }
    DijkstraMode(a, b, second, &n2, &c2, 0, first, n1);
    if (!n2) { Output("No alternative route found."); return; }
    strcpy(line, "Alternative: ");
    for (int i = 0; i < n2; i++) {
        if (i) strcat(line, " -> ");
        strcat(line, graph.junctions[second[i]].name);
    }
    Output(line);
    snprintf(line, sizeof(line), "Alternative weighted cost: %.2f", c2); Output(line);
    Output("The roads in the primary route were excluded to find another route.");
    Status("Alternative route calculated.");
}

/* Summarize network traffic and find the junction with most connected roads. */
void TrafficStatistics(void)
{
    int counts[3] = {0,0,0}, degree[MAX_NODES] = {0};
    int busiest = -1, openRoads = 0, closedRoads = 0;
    double totalDistance = 0.0; char line[256];
    ClearOutput(); Output("========== TRAFFIC STATISTICS ==========");
    if (!graph.roadCount) { Output("No roads available."); return; }
    for (int i = 0; i < graph.roadCount; i++) {
        Road *r = &graph.roads[i];
        counts[r->traffic]++; totalDistance += r->distance;
        degree[r->from]++; degree[r->to]++;
        if (r->closed) closedRoads++; else openRoads++;
    }
    for (int i = 0; i < graph.nodeCount; i++)
        if (busiest < 0 || degree[i] > degree[busiest]) busiest = i;
    snprintf(line, sizeof(line), "Junctions: %d | Total roads: %d", graph.nodeCount, graph.roadCount); Output(line);
    snprintf(line, sizeof(line), "Low: %d | Medium: %d | High: %d", counts[0], counts[1], counts[2]); Output(line);
    snprintf(line, sizeof(line), "Open roads: %d | Closed roads: %d", openRoads, closedRoads); Output(line);
    snprintf(line, sizeof(line), "Average road distance: %.2f", totalDistance / graph.roadCount); Output(line);
    if (busiest >= 0) {
        snprintf(line, sizeof(line), "Busiest junction (highest road connections): %s (%d connections)",
                 graph.junctions[busiest].name, degree[busiest]); Output(line);
    }
    Output("Statistics are based on manually entered/simulated traffic levels.");
    Status("Traffic statistics generated.");
}

/* Load sample network */
void LoadDemo(void)
{
    memset(&graph, 0, sizeof(graph));

    AddRoadData("A", "B", 4, 1);
    AddRoadData("A", "C", 2, 0);
    AddRoadData("C", "B", 1, 2);
    AddRoadData("B", "D", 5, 1);
    AddRoadData("C", "D", 8, 0);
    AddRoadData("D", "E", 2, 2);
    AddRoadData("B", "E", 9, 0);

    SetWindowTextA(hSource, "A");
    SetWindowTextA(hDest, "E");

    ViewRoads();
    Status("Demo network loaded.");
}

/* Clear network */
void ClearNetwork(void)
{
    if (MessageBoxA(NULL, "Delete all junctions and roads?",
        "Confirm", MB_YESNO | MB_ICONQUESTION) == IDYES) {

        memset(&graph, 0, sizeof(graph));
        ClearOutput();
        Output("Network cleared. Load demo or add new roads.");
        Status("Network cleared.");
    }
}

/* DAA complexity analysis */
void DAAAnalysis(void)
{
    ClearOutput();

    Output("========== DAA ANALYSIS ==========");
    Output("Graph Representation: Vertices and Edges");
    Output("");
    Output("1. Dijkstra Algorithm");
    Output("Time: O(V^2 + E)");
    Output("Auxiliary Space: O(V)");
    Output("");
    Output("2. BFS Algorithm");
    Output("Time: O(V * E) with edge-array scanning");
    Output("Space: O(V)");
    Output("");
    Output("3. DFS Algorithm");
    Output("Time: O(V * E) with edge-array scanning");
    Output("Space: O(V)");
    Output("");
    Output("4. Selection Sort");
    Output("Time: O(E^2)");
    Output("Space: O(E)");
    Output("");
    Output("BFS/DFS scan the full road array for each visited junction.");
    Output("Adjacency-list implementations can achieve O(V + E).");
    Output("");
    Output("V = Number of junctions");
    Output("E = Number of roads");
    Output("All roads are treated as undirected.");
    Output("");
    Output("Additional Features:");
    Output("Road closure: closed edges are ignored by route algorithms.");
    Output("Emergency route: Dijkstra using physical distance only.");
    Output("Alternative route: reruns Dijkstra excluding primary-route roads.");
    Output("Traffic statistics: counts traffic levels and junction connections.");
}

/* Create GUI */
void BuildGUI(HWND window)
{
    hFont = CreateFontA(17, 0, 0, 0, FW_NORMAL,
        FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
        "Segoe UI");

    Label(window, "URBAN TRAFFIC SIGNAL & ROUTE COORDINATION",
          20, 12, 650, 28);

    Label(window, "Graph-based traffic management system",
          20, 40, 600, 22);

    Label(window, "ROAD MANAGEMENT", 20, 72, 180, 22);

    Label(window, "From", 20, 100, 60, 20);
    hFrom = Control(window, "EDIT", "A", WS_BORDER,
                    20, 122, 90, 27, ID_FROM);

    Label(window, "To", 125, 100, 50, 20);
    hTo = Control(window, "EDIT", "B", WS_BORDER,
                  125, 122, 90, 27, ID_TO);

    Label(window, "Distance", 230, 100, 75, 20);
    hDistance = Control(window, "EDIT", "4", WS_BORDER,
                         230, 122, 90, 27, ID_DISTANCE);

    Label(window, "Traffic", 335, 100, 65, 20);
    hTraffic = Control(window, "COMBOBOX", "",
        CBS_DROPDOWNLIST | WS_VSCROLL,
        335, 122, 105, 100, ID_TRAFFIC);

    SendMessageA(hTraffic, CB_ADDSTRING, 0, (LPARAM)"Low");
    SendMessageA(hTraffic, CB_ADDSTRING, 0, (LPARAM)"Medium");
    SendMessageA(hTraffic, CB_ADDSTRING, 0, (LPARAM)"High");
    SendMessageA(hTraffic, CB_SETCURSEL, 1, 0);

    Button(window, "Add Road", 455, 122, 95, 27, ID_ADD);
    Button(window, "Update Traffic", 560, 122, 125, 27, ID_UPDATE);
    

    Label(window, "ROUTE AND GRAPH TRAVERSAL", 20, 166, 300, 22);

    Label(window, "Source", 20, 194, 60, 20);
    hSource = Control(window, "EDIT", "A", WS_BORDER,
                      20, 216, 90, 27, ID_SOURCE);

    Label(window, "Destination", 125, 194, 90, 20);
    hDest = Control(window, "EDIT", "E", WS_BORDER,
                    125, 216, 90, 27, ID_DEST);

    Button(window, "Dijkstra Route", 230, 216, 120, 28, ID_ROUTE);
    Button(window, "BFS", 360, 216, 65, 28, ID_BFS);
    Button(window, "DFS", 435, 216, 65, 28, ID_DFS);
    Button(window, "Emergency Route", 510, 216, 120, 28, ID_EMERGENCY);
    Button(window, "Alternative Route", 640, 216, 125, 28, ID_ALTERNATIVE);

    Label(window, "REPORTS AND NETWORK", 20, 264, 250, 22);

    Button(window, "View Roads", 20, 292, 100, 30, ID_ROADS);
    Button(window, "Congestion", 130, 292, 105, 30, ID_CONGESTION);
    Button(window, "Signal Suggestions", 245, 292, 140, 30, ID_SIGNALS);
    Button(window, "Load Demo", 395, 292, 100, 30, ID_DEMO);
    Button(window, "Clear Network", 505, 292, 120, 30, ID_CLEAR);
    Button(window, "DAA Analysis", 635, 292, 105, 30, ID_ANALYSIS);
    Button(window, "Open / Close Road", 20, 328, 150, 30, ID_CLOSURE);
    Button(window, "Traffic Statistics", 180, 328, 140, 30, ID_STATS);

    Label(window, "RESULTS / REPORT", 20, 370, 180, 22);

    hOutput = Control(window, "EDIT", "",
        WS_BORDER | ES_MULTILINE | ES_AUTOVSCROLL |
        ES_READONLY | WS_VSCROLL,
        20, 396, 720, 300, ID_OUTPUT);

    hStatus = Control(window, "STATIC", "Ready.",
        SS_LEFT, 20, 704, 720, 25, ID_STATUS);

    SendMessageA(window, WM_SETFONT, (WPARAM)hFont, TRUE);
}

/* Handle button events */
LRESULT CALLBACK WindowProc(HWND window, UINT message,
                            WPARAM wParam, LPARAM lParam)
{
    (void)lParam;

    switch (message) {
        case WM_CREATE:
            BuildGUI(window);
            LoadDemo();
            return 0;

        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case ID_ADD: AddRoadFromForm(); return 0;
                case ID_UPDATE: UpdateTraffic(); return 0;
                case ID_CLOSURE: ToggleRoadClosure(); return 0;
                case ID_EMERGENCY: EmergencyRoute(); return 0;
                case ID_ALTERNATIVE: AlternativeRoute(); return 0;
                case ID_STATS: TrafficStatistics(); return 0;
                case ID_ROUTE: FindRoute(); return 0;
                case ID_BFS: StartBFS(); return 0;
                case ID_DFS: StartDFS(); return 0;
                case ID_ROADS: ViewRoads(); return 0;
                case ID_CONGESTION: CongestionReport(); return 0;
                case ID_SIGNALS: SignalSuggestions(); return 0;
                case ID_DEMO: LoadDemo(); return 0;
                case ID_CLEAR: ClearNetwork(); return 0;
                case ID_ANALYSIS: DAAAnalysis(); return 0;
            }
            break;

        case WM_DESTROY:
            if (hFont) DeleteObject(hFont);
            PostQuitMessage(0);
            return 0;
    }

    return DefWindowProcA(window, message, wParam, lParam);
}

/* Windows GUI entry point */
int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous,
                   LPSTR commandLine, int showCommand)
{
    WNDCLASSA wc;
    HWND window;
    MSG message;

    (void)previous;
    (void)commandLine;

    memset(&wc, 0, sizeof(wc));

    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.lpszClassName = "TrafficCoordinationApp";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);

    if (!RegisterClassA(&wc)) {
        MessageBoxA(NULL, "Window registration failed.",
                    "Error", MB_OK | MB_ICONERROR);
        return 1;
    }

    window = CreateWindowExA(
        0, wc.lpszClassName,
        "Urban Traffic Signal and Route Coordination System",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 800, 790,
        NULL, NULL, instance, NULL
    );

    if (!window) {
        MessageBoxA(NULL, "Window creation failed.",
                    "Error", MB_OK | MB_ICONERROR);
        return 1;
    }

    ShowWindow(window, showCommand);
    UpdateWindow(window);

    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }

    return (int)message.wParam;
}
