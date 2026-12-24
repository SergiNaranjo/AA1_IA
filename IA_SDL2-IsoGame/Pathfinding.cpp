#include "Pathfinding.hpp"

#include <queue>
#include <vector>
#include <cmath>
#include <chrono>
#include <functional>
#include <utility>

// ARCHIVO: implementación de los 4 algoritmos de pathfinding (BFS, Dijkstra,
// Greedy y A*) sobre la rejilla de casillas de World. Todos comparten:
//   - Movimiento en 8 direcciones (DIRECTIONS) sin cortar esquinas (canMoveTo).
//   - Coste: 1.0 recto, sqrt(2) diagonal (getMovementCost).
//   - Estructuras planas indexadas por y * width + x (getIndex) en lugar de
//     mapas: parent[] guarda de dónde se llegó a cada casilla para poder
//     reconstruir la ruta al final.
//   - Las mismas métricas de salida (exploredNodes, calculationTimeMs, cost)
//     para poder comparar algoritmos en la consola.
// Solo findPath() (al final) es pública; lo demás es `static` (privado al .cpp).

// Las 8 direcciones de movimiento como (dx, dy). Primero las 4 rectas
// (arriba, abajo, izquierda, derecha) y luego las 4 diagonales.
static const int DIRECTIONS[8][2] =
{
    { 0, -1 },
    { 0,  1 },
    {-1,  0 },
    { 1,  0 },
    {-1, -1 },
    { 1, -1 },
    {-1,  1 },
    { 1,  1 }
};

// Convierte (x, y) de casilla a índice en un vector 1D (orden fila a fila).
// Inversa: x = index % width, y = index / width (se usa en cada algoritmo).
static int getIndex(int x, int y, int width)
{
    return y * width + x;
}

// Coste de un paso: si cambian x e y a la vez es diagonal (sqrt(2)), si no, 1.
static float getMovementCost(int dx, int dy)
{
    if (dx != 0 && dy != 0)
    {
        return 1.41421356f;
    }

    return 1.0f;
}


// Heurística h(n): distancia OCTIL desde (x, y) hasta el destino.
// Es la distancia exacta en una rejilla de 8 direcciones sin obstáculos:
// se hacen tantas diagonales como permita el eje corto (min(dx, dy)) y el
// resto en recto. Fórmula: max + (sqrt(2) - 1) * min.
// Es ADMISIBLE (nunca sobreestima el coste real), por eso A* sigue siendo
// óptimo con ella.
static float calculateHeuristic(
    int x,
    int y,
    int goalX,
    int goalY)
{
    int dx = std::abs(goalX - x);
    int dy = std::abs(goalY - y);

    int diagonal = (dx < dy) ? dx : dy;   // pasos diagonales = el menor de los dos
    int straight = (dx > dy) ? dx : dy;   // pasos totales = el mayor de los dos

    return (float)straight +
        (1.41421356f - 1.0f) * diagonal;
}


// ¿Se puede pasar de (x, y) a (x+dx, y+dy)?
// Además de que la casilla destino sea caminable, en las diagonales se exige
// que las dos casillas laterales también lo sean: así el agente no "corta
// esquinas" pasando entre dos obstáculos en diagonal.
static bool canMoveTo(
    const World& world,
    int x,
    int y,
    int dx,
    int dy
)
{
    int nextX = x + dx;
    int nextY = y + dy;

    if (!world.isWalkable(nextX, nextY))
        return false;

    // Diagonal: comprobar también las dos casillas adyacentes (anti-esquinas).
    if (dx != 0 && dy != 0)
    {
        if (!world.isWalkable(x + dx, y))
            return false;

        if (!world.isWalkable(x, y + dy))
            return false;
    }

    return true;
}

// ============================================================================
// BFS (búsqueda en anchura)
// Frontera = cola FIFO: se expande por "capas" de igual número de pasos.
// Ignora los costes, así que la ruta tiene el mínimo de casillas pero no
// necesariamente la mínima distancia (una diagonal cuesta igual que un recto
// para el orden de exploración). Por eso el coste se calcula al final.
// ============================================================================
static PathResult runBFS(
    const World& world,
    const PathNode& start,
    const PathNode& goal)
{
    PathResult result;

    auto startTime = std::chrono::high_resolution_clock::now();

    // Caso base: si inicio o destino están bloqueados no hay ruta posible.
    // Se devuelve el resultado vacío (found = false) con el tiempo medido.
    if (!world.isWalkable(start.x, start.y) || !world.isWalkable(goal.x, goal.y))
    {
        auto endTime = std::chrono::high_resolution_clock::now();

        result.calculationTimeMs =
            std::chrono::duration<double, std::milli>(
                endTime - startTime
            ).count();

        return result;
    }

    const int width = world.widthTiles;
    const int height = world.heightTiles;
    const int totalTiles = width * height;

    std::queue<PathNode> frontier;               // casillas pendientes de expandir

    std::vector<bool> visited(totalTiles, false); // ya encoladas (evita repetir)
    std::vector<int> parent(totalTiles, -1);      // parent[i] = casilla desde la que se llegó a i

    int startIndex = getIndex(start.x, start.y, width);
    int goalIndex = getIndex(goal.x, goal.y, width);

    frontier.push(start);
    visited[startIndex] = true;

    bool found = false;

    while (!frontier.empty())
    {
        PathNode current = frontier.front();
        frontier.pop();

        result.exploredNodes++;   // un nodo expandido más

        int currentIndex = getIndex(current.x, current.y, width);

        // Si hemos llegado al destino, paramos: BFS ya garantiza el menor
        // número de pasos.
        if (currentIndex == goalIndex)
        {
            found = true;
            break;
        }

        // Expandir los vecinos en las 8 direcciones.
        for (int i = 0; i < 8; i++)
        {
            int dx = DIRECTIONS[i][0];
            int dy = DIRECTIONS[i][1];

            int nextX = current.x + dx;
            int nextY = current.y + dy;

            if (!canMoveTo(world, current.x, current.y, dx, dy))
                continue;

            int nextIndex = getIndex(nextX, nextY, width);

            if (visited[nextIndex])
                continue;

            // Se marca como visitado al ENCOLAR (no al sacar): así una casilla
            // nunca entra dos veces en la cola.
            visited[nextIndex] = true;
            parent[nextIndex] = currentIndex;

            frontier.push({ nextX, nextY });
        }
    }

    if (found)
    {
        result.found = true;

        // Reconstruir la ruta yendo hacia atrás: destino -> ... -> inicio
        // siguiendo parent[] (queda en orden inverso).
        int currentIndex = goalIndex;

        while (currentIndex != -1)
        {
            int x = currentIndex % width;
            int y = currentIndex / width;

            result.path.push_back({ x, y });

            if (currentIndex == startIndex)
                break;

            currentIndex = parent[currentIndex];
        }

        // Invertir para dejar la ruta ordenada INICIO -> DESTINO.
        std::vector<PathNode> orderedPath;

        for (int i = (int)result.path.size() - 1; i >= 0; i--)
        {
            orderedPath.push_back(result.path[i]);
        }

        result.path = orderedPath;

        // BFS no acumula costes mientras busca: se suman a posteriori
        // recorriendo la ruta final paso a paso.
        for (size_t i = 1; i < result.path.size(); i++)
        {
            int dx = result.path[i].x - result.path[i - 1].x;
            int dy = result.path[i].y - result.path[i - 1].y;

            result.cost += getMovementCost(dx, dy);
        }
    }

    auto endTime = std::chrono::high_resolution_clock::now();

    result.calculationTimeMs =
        std::chrono::duration<double, std::milli>(
            endTime - startTime
        ).count();

    return result;
}


// ============================================================================
// Dijkstra
// Frontera = cola de prioridad ordenada por coste acumulado g(n) (el menor
// primero). Garantiza la ruta de menor coste real, pero no usa ninguna idea
// de dónde está el destino, así que expande casillas en todas direcciones.
// ============================================================================
static PathResult runDijkstra(
    const World& world,
    const PathNode& start,
    const PathNode& goal)
{
    PathResult result;

    auto startTime = std::chrono::high_resolution_clock::now();

    if (!world.isWalkable(start.x, start.y) ||
        !world.isWalkable(goal.x, goal.y))
    {
        auto endTime = std::chrono::high_resolution_clock::now();

        result.calculationTimeMs =
            std::chrono::duration<double, std::milli>(
                endTime - startTime
            ).count();

        return result;
    }

    const int width = world.widthTiles;
    const int height = world.heightTiles;
    const int totalTiles = width * height;

    // Cola de prioridad: pares (coste, índice). std::greater convierte el
    // heap máximo de la STL en un heap MÍNIMO: sale primero el menor coste.
    std::priority_queue<
        std::pair<float, int>,
        std::vector<std::pair<float, int>>,
        std::greater<std::pair<float, int>>
    > frontier;

    std::vector<float> distances(totalTiles, INFINITY); // mejor coste conocido hasta cada casilla
    std::vector<int> parent(totalTiles, -1);
    std::vector<bool> visited(totalTiles, false);        // ya expandida (coste definitivo)

    int startIndex = getIndex(start.x, start.y, width);
    int goalIndex = getIndex(goal.x, goal.y, width);

    distances[startIndex] = 0.0f;

    frontier.push({ 0.0f, startIndex });

    bool found = false;

    while (!frontier.empty())
    {
        int currentIndex = frontier.top().second;
        float currentCost = frontier.top().first;

        frontier.pop();

        // "Lazy deletion": std::priority_queue no permite actualizar
        // prioridades, así que una casilla puede estar varias veces en la
        // cola con costes distintos. Aquí se descartan las entradas obsoletas.
        if (visited[currentIndex])
            continue;

        if (currentCost > distances[currentIndex])
            continue;

        visited[currentIndex] = true;
        result.exploredNodes++;

        int currentX = currentIndex % width;
        int currentY = currentIndex / width;

        if (currentIndex == goalIndex)
        {
            found = true;
            break;
        }

        for (int i = 0; i < 8; i++)
        {
            int dx = DIRECTIONS[i][0];
            int dy = DIRECTIONS[i][1];

            int nextX = currentX + dx;
            int nextY = currentY + dy;

            if (!canMoveTo(world, currentX, currentY, dx, dy))
                continue;

            int nextIndex = getIndex(nextX, nextY, width);

            if (visited[nextIndex])
                continue;

            float newCost =
                currentCost + getMovementCost(dx, dy);

            // Relajación: si este camino a la vecina es mejor que el mejor
            // conocido, se actualiza su coste y su padre, y se reencola.
            if (newCost < distances[nextIndex])
            {
                distances[nextIndex] = newCost;
                parent[nextIndex] = currentIndex;

                frontier.push({ newCost, nextIndex });
            }
        }
    }

    if (found)
    {
        result.found = true;
        result.cost = distances[goalIndex];   // el coste ya está acumulado

        // Reconstruir la ruta (destino -> inicio)
        int currentIndex = goalIndex;

        while (currentIndex != -1)
        {
            int x = currentIndex % width;
            int y = currentIndex / width;

            result.path.push_back({ x, y });

            if (currentIndex == startIndex)
                break;

            currentIndex = parent[currentIndex];
        }

        // Invertir la ruta (inicio -> destino)
        std::vector<PathNode> orderedPath;

        for (int i = (int)result.path.size() - 1; i >= 0; i--)
        {
            orderedPath.push_back(result.path[i]);
        }

        result.path = orderedPath;
    }

    auto endTime = std::chrono::high_resolution_clock::now();

    result.calculationTimeMs =
        std::chrono::duration<double, std::milli>(
            endTime - startTime
        ).count();

    return result;
}



// ============================================================================
// Greedy Best-First
// Frontera = cola de prioridad ordenada SOLO por la heurística h(n): siempre
// expande la casilla que "parece" más cercana al destino. Explora muy pocos
// nodos y es muy rápido, pero ignora el coste ya recorrido, así que la ruta
// puede ser larga o dar rodeos (no es óptima).
// ============================================================================
static PathResult runGreedy(
    const World& world,
    const PathNode& start,
    const PathNode& goal)
{
    PathResult result;

    auto startTime = std::chrono::high_resolution_clock::now();

    if (!world.isWalkable(start.x, start.y) ||
        !world.isWalkable(goal.x, goal.y))
    {
        auto endTime = std::chrono::high_resolution_clock::now();

        result.calculationTimeMs =
            std::chrono::duration<double, std::milli>(
                endTime - startTime
            ).count();

        return result;
    }

    const int width = world.widthTiles;
    const int height = world.heightTiles;
    const int totalTiles = width * height;

    std::priority_queue<
        std::pair<float, int>,
        std::vector<std::pair<float, int>>,
        std::greater<std::pair<float, int>>
    > frontier;

    std::vector<bool> visited(totalTiles, false);     // ya expandida
    std::vector<bool> discovered(totalTiles, false);  // ya descubierta (con padre asignado)
    std::vector<int> parent(totalTiles, -1);

    int startIndex = getIndex(start.x, start.y, width);
    int goalIndex = getIndex(goal.x, goal.y, width);

    discovered[startIndex] = true;

    float initialHeuristic = calculateHeuristic(
        start.x, start.y,
        goal.x, goal.y
    );

    frontier.push({ initialHeuristic, startIndex });

    bool found = false;

    while (!frontier.empty())
    {
        int currentIndex = frontier.top().second;
        frontier.pop();

        if (visited[currentIndex])
            continue;

        visited[currentIndex] = true;
        result.exploredNodes++;

        int currentX = currentIndex % width;
        int currentY = currentIndex / width;

        if (currentIndex == goalIndex)
        {
            found = true;
            break;
        }

        for (int i = 0; i < 8; i++)
        {
            int dx = DIRECTIONS[i][0];
            int dy = DIRECTIONS[i][1];

            int nextX = currentX + dx;
            int nextY = currentY + dy;

            if (!canMoveTo(world, currentX, currentY, dx, dy))
                continue;

            int nextIndex = getIndex(nextX, nextY, width);

            // A diferencia de Dijkstra/A*, aquí una casilla se descubre UNA
            // sola vez y su padre no se corrige después: no hay "relajación"
            // porque no se lleva cuenta del coste recorrido.
            if (discovered[nextIndex])
                continue;

            discovered[nextIndex] = true;
            parent[nextIndex] = currentIndex;

            // Prioridad = solo h(n) (distancia estimada al destino).
            float heuristic = calculateHeuristic(
                nextX, nextY,
                goal.x, goal.y
            );

            frontier.push({ heuristic, nextIndex });
        }
    }

    if (found)
    {
        result.found = true;

        // Reconstruir la ruta (destino -> inicio)
        int currentIndex = goalIndex;

        while (currentIndex != -1)
        {
            int x = currentIndex % width;
            int y = currentIndex / width;

            result.path.push_back({ x, y });

            if (currentIndex == startIndex)
                break;

            currentIndex = parent[currentIndex];
        }

        // Invertir la ruta (inicio -> destino)
        std::vector<PathNode> orderedPath;

        for (int i = (int)result.path.size() - 1; i >= 0; i--)
        {
            orderedPath.push_back(result.path[i]);
        }

        result.path = orderedPath;

        // Greedy no acumula g(n): el coste se suma sobre la ruta final.
        for (size_t i = 1; i < result.path.size(); i++)
        {
            int dx = result.path[i].x - result.path[i - 1].x;
            int dy = result.path[i].y - result.path[i - 1].y;

            result.cost += getMovementCost(dx, dy);
        }
    }

    auto endTime = std::chrono::high_resolution_clock::now();

    result.calculationTimeMs =
        std::chrono::duration<double, std::milli>(
            endTime - startTime
        ).count();

    return result;
}



// ============================================================================
// A*
// Frontera = cola de prioridad ordenada por f(n) = g(n) + h(n):
//   g(n) = coste real acumulado desde el inicio (como Dijkstra)
//   h(n) = estimación hasta el destino (como Greedy)
// Con una h admisible (la distancia octil) encuentra la ruta óptima
// expandiendo bastantes menos nodos que Dijkstra.
// ============================================================================
static PathResult runAStar(
    const World& world,
    const PathNode& start,
    const PathNode& goal)
{
    PathResult result;

    auto startTime = std::chrono::high_resolution_clock::now();

    if (!world.isWalkable(start.x, start.y) ||
        !world.isWalkable(goal.x, goal.y))
    {
        auto endTime = std::chrono::high_resolution_clock::now();

        result.calculationTimeMs =
            std::chrono::duration<double, std::milli>(
                endTime - startTime
            ).count();

        return result;
    }

    const int width = world.widthTiles;
    const int height = world.heightTiles;
    const int totalTiles = width * height;

    // Pares (f, índice): sale primero el menor f = g + h.
    std::priority_queue<
        std::pair<float, int>,
        std::vector<std::pair<float, int>>,
        std::greater<std::pair<float, int>>
    > frontier;

    std::vector<float> gScore(totalTiles, INFINITY);  // mejor g(n) conocido por casilla
    std::vector<int> parent(totalTiles, -1);
    std::vector<bool> visited(totalTiles, false);     // ya expandida (cerrada)

    int startIndex = getIndex(start.x, start.y, width);
    int goalIndex = getIndex(goal.x, goal.y, width);

    gScore[startIndex] = 0.0f;

    // f inicial = 0 + h(inicio)
    float initialHeuristic = calculateHeuristic(
        start.x, start.y,
        goal.x, goal.y
    );

    frontier.push({ initialHeuristic, startIndex });

    bool found = false;

    while (!frontier.empty())
    {
        float currentPriority = frontier.top().first;
        int currentIndex = frontier.top().second;

        frontier.pop();

        if (visited[currentIndex])
            continue;

        int currentX = currentIndex % width;
        int currentY = currentIndex / width;

        // Descartar entradas obsoletas de la cola: si la prioridad guardada
        // es mayor que f actual de la casilla (porque luego se encontró un
        // camino mejor), esta entrada ya no vale. El 0.0001f es una tolerancia
        // para evitar errores de redondeo al comparar floats.
        float expectedPriority = gScore[currentIndex] +
            calculateHeuristic(
                currentX, currentY,
                goal.x, goal.y
            );

        if (currentPriority > expectedPriority + 0.0001f)
            continue;

        visited[currentIndex] = true;
        result.exploredNodes++;

        if (currentIndex == goalIndex)
        {
            found = true;
            break;
        }

        for (int i = 0; i < 8; i++)
        {
            int dx = DIRECTIONS[i][0];
            int dy = DIRECTIONS[i][1];

            int nextX = currentX + dx;
            int nextY = currentY + dy;

            if (!canMoveTo(world, currentX, currentY, dx, dy))
                continue;

            int nextIndex = getIndex(nextX, nextY, width);

            if (visited[nextIndex])
                continue;

            float movementCost = getMovementCost(dx, dy);

            // g tentativa: coste hasta la actual + coste del paso a la vecina.
            float tentativeG =
                gScore[currentIndex] + movementCost;

            // Solo si este camino mejora el mejor g conocido de la vecina se
            // actualiza y se reencola con su nueva prioridad f = g + h.
            if (tentativeG < gScore[nextIndex])
            {
                gScore[nextIndex] = tentativeG;
                parent[nextIndex] = currentIndex;

                float heuristic = calculateHeuristic(
                    nextX, nextY,
                    goal.x, goal.y
                );

                float fScore = tentativeG + heuristic;

                frontier.push({ fScore, nextIndex });
            }
        }
    }

    if (found)
    {
        result.found = true;
        result.cost = gScore[goalIndex];   // g del destino = coste total de la ruta

        // Reconstruir la ruta (destino -> inicio)
        int currentIndex = goalIndex;

        while (currentIndex != -1)
        {
            int x = currentIndex % width;
            int y = currentIndex / width;

            result.path.push_back({ x, y });

            if (currentIndex == startIndex)
                break;

            currentIndex = parent[currentIndex];
        }

        // Invertir la ruta (inicio -> destino)
        std::vector<PathNode> orderedPath;

        for (int i = (int)result.path.size() - 1; i >= 0; i--)
        {
            orderedPath.push_back(result.path[i]);
        }

        result.path = orderedPath;
    }

    auto endTime = std::chrono::high_resolution_clock::now();

    result.calculationTimeMs =
        std::chrono::duration<double, std::milli>(
            endTime - startTime
        ).count();

    return result;
}


// Punto de entrada público: despacha al algoritmo elegido. Game lo llama
// desde calculateSelectedPath() con el algoritmo seleccionado (teclas 1..4).
PathResult findPath(const World& world, const PathNode& start, const PathNode& goal, PathfindingAlgorithm algorithm)
{
    switch (algorithm)
    {
    case PathfindingAlgorithm::BFS:
        return runBFS(world, start, goal);
    case PathfindingAlgorithm::DIJKSTRA:
        return runDijkstra(world, start, goal);
    case PathfindingAlgorithm::GREEDY:
        return runGreedy(world, start, goal);
    case PathfindingAlgorithm::ASTAR:
        return runAStar(world, start, goal);
    default:
        return PathResult();   // algoritmo desconocido: resultado vacío (found = false)
    }
}
