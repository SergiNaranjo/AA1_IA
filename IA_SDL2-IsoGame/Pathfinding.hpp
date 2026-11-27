#pragma once

#include <vector>
#include <cstddef>

#include "../IA_SDL2-IsoGame/engine/World.hpp"

// ARCHIVO: contrato público del módulo de pathfinding. Solo declara los tipos
// y la función de entrada findPath(); la implementación de los cuatro
// algoritmos está en Pathfinding.cpp (como funciones estáticas privadas).
// Lo usa Game::calculateSelectedPath() para calcular la ruta del ejército.
//
// Uso típico:
//     PathNode start{ 2, 2 }, goal{ 20, 15 };
//     PathResult res = findPath(world, start, goal, PathfindingAlgorithm::ASTAR);
//     if (res.found) { /* recorrer res.path */ }

// Un nodo del grafo de búsqueda = una casilla (tile) del mapa.
// Las coordenadas son de casilla (columna, fila), NO de píxeles ni de mundo.
struct PathNode
{
	int x;   // columna de la casilla
	int y;   // fila de la casilla
};

// Algoritmos disponibles. En Game se cambian en tiempo de ejecución con
// las teclas 1..4 (BFS, Dijkstra, Greedy, A*).
enum class PathfindingAlgorithm
{
	// Búsqueda en anchura: explora por capas. Encuentra el camino con menos
	// casillas, pero ignora el coste real (una diagonal cuenta igual que un
	// paso recto), así que no garantiza el camino más corto en distancia.
	BFS,

	// Explora siempre el nodo con menor coste acumulado g(n). Garantiza la
	// ruta óptima, pero explora muchos nodos porque no sabe hacia dónde
	// está el destino.
	DIJKSTRA,

	// Búsqueda voraz: solo mira la heurística h(n) (distancia estimada al
	// destino). Muy rápida y explora pocos nodos, pero NO garantiza la
	// ruta óptima.
	GREEDY,

	// Combina ambos: prioridad f(n) = g(n) + h(n). Con una heurística
	// admisible (como la distancia octil usada aquí) devuelve la ruta
	// óptima explorando menos nodos que Dijkstra.
	ASTAR
};

// Resultado de una búsqueda: la ruta y las métricas para comparar algoritmos.
struct PathResult
{
	// Casillas de la ruta ordenadas de INICIO a DESTINO (ambos incluidos).
	// Está vacía si no se encontró ruta.
	std::vector<PathNode> path;

	// Coste total de la ruta: 1.0 por paso recto, sqrt(2) ? 1.414 por diagonal.
	float cost = 0.0f;

	// Número de nodos expandidos (sacados de la frontera). Es la métrica
	// principal para comparar la eficiencia de los algoritmos.
	std::size_t exploredNodes = 0;

	// Tiempo de cálculo en milisegundos (medido con std::chrono).
	double calculationTimeMs = 0.0;

	// true si se llegó al destino. Si es false, path está vacío; ocurre
	// cuando inicio o destino no son caminables o no hay camino posible.
	bool found = false;
};

// Resumen: calcula una ruta entre dos casillas con el algoritmo elegido.
// Entradas: world - mapa (se usa world.isWalkable() para saber qué casillas
//           están bloqueadas por objetos); start/goal - casillas de origen
//           y destino; algorithm - qué algoritmo ejecutar.
// Salida: un PathResult (consulta .found antes de usar .path).
// Nota: el movimiento es en 8 direcciones y se evita "cortar esquinas"
// en diagonal si alguna de las dos casillas adyacentes está bloqueada.
PathResult findPath(
	const World& world,
	const PathNode& start,
	const PathNode& goal,
	PathfindingAlgorithm algorithm
);
