#pragma once
#ifndef ENGINE_TSP_HPP
#define ENGINE_TSP_HPP
#include <vector>
#include "Pathfinding.hpp"

// AA3 - Apartado 2: TSP entre banderas.
// Convenio de nodos: 0 = inicio del ejercito, 1..K = banderas, K+1 = objetivo
// final (opcional). El ejercito sale de 0, pasa por TODAS las banderas y acaba
// en el objetivo final (si lo hay). Se busca el orden de banderas de menor coste.
namespace Tsp
{
    struct Problem
    {
        std::vector<PathNode> nodes;   // inicio, banderas..., [objetivo]
        int  K = 0;                    // numero de banderas
        bool hasGoal = true;
        std::vector<float> dist;       // matriz n x n (n = nodes.size())
        int  n() const { return (int)nodes.size(); }
        float d(int i, int j) const { return dist[(size_t)i * nodes.size() + j]; }
        int  goalIndex() const { return hasGoal ? K + 1 : -1; }
    };

    struct Result
    {
        std::vector<int> order;   // indices de nodo (1..K) en orden de visita
        float  cost = 0.0f;       // coste total inicio -> banderas -> [objetivo]
        double timeMs = 0.0;      // tiempo de calculo del orden (SIN la matriz)
    };

    // Rellena p.dist llamando a tu A* K(K+1)/2-ish veces (simetrica).
    // Devuelve el tiempo total en ms. Distancia sin ruta = INFINITY.
    double buildDistanceMatrix(const World& world, Problem& p);

    Result bruteForce(const Problem& p);        // todas las K! permutaciones
    Result nearestNeighbor(const Problem& p);   // heuristica voraz O(K^2)
    Result nearestNeighbor2Opt(const Problem& p); // NN + mejora 2-opt (extra)

    float routeCost(const Problem& p, const std::vector<int>& order);

    // Ruta completa en casillas: concatena los tramos A* siguiendo 'order'.
    std::vector<PathNode> buildFullPath(const World& world, const Problem& p,
        const std::vector<int>& order);

    // Benchmark por consola (CSV-like). Ver TSP.cpp.
    void runBenchmark(const World& world, int maxK = 11, int trials = 10);
}
#endif