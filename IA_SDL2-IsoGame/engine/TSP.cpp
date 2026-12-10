#include "TSP.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <numeric>
#include <random>

namespace Tsp
{
    using Clock = std::chrono::steady_clock;
    static double msSince(Clock::time_point t0)
    {
        return std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
    }

    double buildDistanceMatrix(const World& world, Problem& p)
    {
        auto t0 = Clock::now();
        const int n = p.n();
        p.dist.assign((size_t)n * n, 0.0f);
        for (int i = 0; i < n; ++i)
            for (int j = i + 1; j < n; ++j)
            {
                PathResult r = findPath(world, p.nodes[i], p.nodes[j], PathfindingAlgorithm::ASTAR);
                float c = r.found ? r.cost : INFINITY;
                p.dist[(size_t)i * n + j] = c;   // el coste de la rejilla es simetrico
                p.dist[(size_t)j * n + i] = c;
            }
        return msSince(t0);
    }

    float routeCost(const Problem& p, const std::vector<int>& order)
    {
        if (order.empty()) return 0.0f;
        float c = p.d(0, order[0]);
        for (size_t i = 1; i < order.size(); ++i) c += p.d(order[i - 1], order[i]);
        if (p.hasGoal) c += p.d(order.back(), p.goalIndex());
        return c;
    }

    // ---- Fuerza bruta: K! permutaciones (el inicio y el final estan fijos) ----
    Result bruteForce(const Problem& p)
    {
        Result res;
        auto t0 = Clock::now();
        std::vector<int> perm(p.K);
        std::iota(perm.begin(), perm.end(), 1);          // banderas 1..K (ya ordenadas)
        float best = INFINITY;
        std::vector<int> bestPerm = perm;
        do {
            float c = p.d(0, perm[0]);
            for (int i = 1; i < p.K; ++i) c += p.d(perm[i - 1], perm[i]);
            if (p.hasGoal) c += p.d(perm.back(), p.goalIndex());
            if (c < best) { best = c; bestPerm = perm; }
        } while (std::next_permutation(perm.begin(), perm.end()));
        res.order = bestPerm;
        res.cost = best;
        res.timeMs = msSince(t0);
        return res;
    }

    // ---- Vecino mas cercano ----
    static std::vector<int> nnOrder(const Problem& p)
    {
        std::vector<bool> used(p.n(), false);
        std::vector<int> order;
        int cur = 0;
        for (int step = 0; step < p.K; ++step)
        {
            int bestJ = -1; float bestD = INFINITY;
            for (int j = 1; j <= p.K; ++j)
                if (!used[j] && (bestJ == -1 || p.d(cur, j) < bestD)) { bestJ = j; bestD = p.d(cur, j); }
            used[bestJ] = true;
            order.push_back(bestJ);
            cur = bestJ;
        }
        return order;
    }

    Result nearestNeighbor(const Problem& p)
    {
        Result res;
        auto t0 = Clock::now();
        res.order = nnOrder(p);
        res.cost = routeCost(p, res.order);
        res.timeMs = msSince(t0);
        return res;
    }

    // ---- NN + 2-opt (camino abierto con extremos fijos) ----
    Result nearestNeighbor2Opt(const Problem& p)
    {
        Result res;
        auto t0 = Clock::now();
        std::vector<int> o = nnOrder(p);
        float best = routeCost(p, o);
        bool improved = true;
        while (improved)
        {
            improved = false;
            for (int i = 0; i < p.K - 1; ++i)
                for (int j = i + 1; j < p.K; ++j)
                {
                    std::reverse(o.begin() + i, o.begin() + j + 1);
                    float c = routeCost(p, o);
                    if (c + 1e-4f < best) { best = c; improved = true; }
                    else std::reverse(o.begin() + i, o.begin() + j + 1);   // deshacer
                }
        }
        res.order = o; res.cost = best; res.timeMs = msSince(t0);
        return res;
    }

    std::vector<PathNode> buildFullPath(const World& world, const Problem& p,
        const std::vector<int>& order)
    {
        std::vector<int> seq;
        seq.push_back(0);
        seq.insert(seq.end(), order.begin(), order.end());
        if (p.hasGoal) seq.push_back(p.goalIndex());

        std::vector<PathNode> full;
        for (size_t i = 1; i < seq.size(); ++i)
        {
            PathResult r = findPath(world, p.nodes[seq[i - 1]], p.nodes[seq[i]], PathfindingAlgorithm::ASTAR);
            if (!r.found) continue;
            size_t from = full.empty() ? 0 : 1;   // no duplicar la casilla de union
            full.insert(full.end(), r.path.begin() + from, r.path.end());
        }
        return full;
    }

    // ---- Benchmark ----
    static PathNode randomWalkable(const World& w, std::mt19937& rng)
    {
        std::uniform_int_distribution<int> dx(0, w.widthTiles - 1), dy(0, w.heightTiles - 1);
        for (;;) {
            int x = dx(rng), y = dy(rng);
            if (w.isWalkable(x, y)) return PathNode{ x, y };
        }
    }

    void runBenchmark(const World& world, int maxK, int trials)
    {
        std::mt19937 rng(12345);   // semilla fija -> resultados reproducibles
        std::printf("TSP benchmark: %d instancias aleatorias por K (medias)\n", trials);
        std::printf("%3s | %10s | %10s | %9s | %9s | %9s | %9s | %7s | %7s\n",
            "K", "matriz ms", "brute ms", "NN ms", "NN+2opt ms", "opt", "NN", "NN/opt", "2opt/opt");
        int firstOver16 = -1;
        for (int K = 2; K <= maxK; ++K)
        {
            int valid = 0;
            double mat = 0, tb = 0, tn = 0, t2 = 0, cOpt = 0, cNN = 0, c2 = 0, ratioNN = 0, ratio2 = 0;
            for (int t = 0; t < trials * 4 && valid < trials; ++t)
            {
                Problem p; p.K = K; p.hasGoal = true;
                for (int i = 0; i < K + 2; ++i) p.nodes.push_back(randomWalkable(world, rng));
                mat += buildDistanceMatrix(world, p);
                bool reachable = true;
                for (float v : p.dist) if (std::isinf(v)) reachable = false;
                if (!reachable) continue;   // instancia con puntos aislados: se descarta
                ++valid;
                Result b = bruteForce(p), nn = nearestNeighbor(p), t2o = nearestNeighbor2Opt(p);
                tb += b.timeMs; tn += nn.timeMs; t2 += t2o.timeMs;
                cOpt += b.cost; cNN += nn.cost; c2 += t2o.cost;
                ratioNN += nn.cost / b.cost; ratio2 += t2o.cost / b.cost;
            }
            double s = valid > 0 ? 1.0 / valid : 0.0;
            std::printf("%3d | %10.3f | %10.3f | %9.4f | %9.4f | %9.1f | %9.1f | %7.3f | %7.3f\n",
                K, mat * s, tb * s, tn * s, t2 * s, cOpt * s, cNN * s, ratioNN * s, ratio2 * s);
            if (firstOver16 < 0 && tb * s > 16.0) firstOver16 = K;
            if (tb * s > 1500.0) break;   // no seguir cuando ya tarda segundos
        }
        if (firstOver16 > 0) std::printf("Fuerza bruta supera 16 ms a partir de K = %d\n", firstOver16);
        else std::printf("Fuerza bruta NO supera 16 ms hasta K = %d (sube maxK)\n", maxK);
    }
}