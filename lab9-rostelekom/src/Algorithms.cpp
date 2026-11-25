#include "Algorithms.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <queue>
#include <set>
#include <sstream>
#include <stdexcept>
#include <tuple>

namespace graph
{
    namespace
    {
        using Adjacency = std::map<int, std::vector<std::pair<int, Edge>>>;

        Adjacency adjacency(const Graph& g)
        {
            Adjacency adj;
            for (int v : g.vertices)
            {
                if (v < 0 || !adj.emplace(v, std::vector<std::pair<int, Edge>>{}).second)
                {
                    throw std::invalid_argument("Duplicate or negative vertex ID");
                }
            }
            std::set<int> ids;
            for (const auto& e : g.edges)
            {
                if (!adj.count(e.a) || !adj.count(e.b) || e.a == e.b || !std::isfinite(e.weight) ||
                    !ids.insert(e.id).second)
                {
                    throw std::invalid_argument("Invalid undirected edge");
                }
                adj.at(e.a).push_back({e.b, e});
                adj.at(e.b).push_back({e.a, e});
            }
            for (auto& entry : adj)
            {
                std::sort(
                    entry.second.begin(), entry.second.end(), [](const auto& a, const auto& b)
                    { return std::tie(a.first, a.second.id) < std::tie(b.first, b.second.id); });
            }
            return adj;
        }

        void visit(Result& r, int v, int edge)
        {
            r.order.push_back(v);
            if (edge != -1)
            {
                r.selectedEdges.push_back(edge);
            }
            r.steps.push_back({v, edge, "Посещена вершина #" + std::to_string(v)});
        }

        std::string forestSummary(const Result& r)
        {
            std::ostringstream out;
            out << "Минимальный остовный лес: компонент " << r.components << ", рёбер "
                << r.selectedEdges.size() << ", суммарный вес " << r.totalWeight;
            return out.str();
        }
    }

    TraversalPath traceTraversalPath(const Graph& graph, const Result& traversal, int start,
                                     int target)
    {
        if (std::find(traversal.order.begin(), traversal.order.end(), start) ==
                traversal.order.end() ||
            std::find(traversal.order.begin(), traversal.order.end(), target) ==
                traversal.order.end())
        {
            return {};
        }

        std::map<int, Edge> edgesById;
        for (const auto& edge : graph.edges)
        {
            edgesById.emplace(edge.id, edge);
        }

        std::map<int, std::pair<int, int>> parents;
        for (const auto& step : traversal.steps)
        {
            if (step.edge != -1)
            {
                const auto& edge = edgesById.at(step.edge);
                const int parent = edge.a == step.vertex ? edge.b : edge.a;
                parents[step.vertex] = {parent, edge.id};
            }
        }

        TraversalPath path;
        int current = target;
        while (current != start)
        {
            const auto parent = parents.find(current);
            if (parent == parents.end() || path.vertices.size() >= traversal.order.size())
            {
                return {};
            }
            path.vertices.push_back(current);
            path.edges.push_back(parent->second.second);
            current = parent->second.first;
        }
        path.vertices.push_back(start);
        std::reverse(path.vertices.begin(), path.vertices.end());
        std::reverse(path.edges.begin(), path.edges.end());
        path.length = static_cast<int>(path.edges.size());
        return path;
    }

    Result BreadthFirst::run(const Graph& g, int start) const
    {
        auto adj = adjacency(g);
        Result r;
        if (!adj.count(start))
        {
            r.summary = "Выберите начальную вершину.";
            return r;
        }
        std::set<int> seen{start};
        std::queue<std::pair<int, int>> queue;
        queue.push({start, -1});
        while (!queue.empty())
        {
            auto [v, edge] = queue.front();
            queue.pop();
            visit(r, v, edge);
            for (const auto& [next, e] : adj.at(v))
            {
                if (seen.insert(next).second)
                {
                    queue.push({next, e.id});
                }
            }
        }
        r.components = 1;
        r.summary = "BFS: вершин посещено " + std::to_string(r.order.size()) + " из " +
                    std::to_string(adj.size());
        return r;
    }

    Result DepthFirst::run(const Graph& g, int start) const
    {
        auto adj = adjacency(g);
        Result r;
        if (!adj.count(start))
        {
            r.summary = "Выберите начальную вершину.";
            return r;
        }
        std::set<int> seen;
        std::vector<std::pair<int, int>> stack{{start, -1}};
        while (!stack.empty())
        {
            auto [v, edge] = stack.back();
            stack.pop_back();
            if (!seen.insert(v).second)
            {
                continue;
            }
            visit(r, v, edge);
            const auto& neighbors = adj.at(v);
            for (auto it = neighbors.rbegin(); it != neighbors.rend(); ++it)
            {
                if (!seen.count(it->first))
                {
                    stack.push_back({it->first, it->second.id});
                }
            }
        }
        r.components = 1;
        r.summary =
            "DFS: посещено " + std::to_string(r.order.size()) + " из " + std::to_string(adj.size());
        return r;
    }

    Result Prim::run(const Graph& g, int start) const
    {
        auto adj = adjacency(g);
        Result r;
        std::set<int> seen;
        std::vector<int> roots;
        if (adj.count(start))
        {
            roots.push_back(start);
        }
        for (const auto& [v, unused] : adj)
        {
            if (v != start)
            {
                roots.push_back(v);
            }
        }
        using Candidate = std::tuple<double, int, int>; // weight, edge ID, destination
        std::priority_queue<Candidate, std::vector<Candidate>, std::greater<Candidate>> queue;
        auto enqueue = [&](int v)
        {
            for (const auto& [next, e] : adj.at(v))
            {
                if (!seen.count(next))
                {
                    queue.push({e.weight, e.id, next});
                }
            }
        };
        for (int root : roots)
        {
            if (!seen.insert(root).second)
            {
                continue;
            }
            ++r.components;
            visit(r, root, -1);
            enqueue(root);
            while (!queue.empty())
            {
                auto [weight, edge, next] = queue.top();
                queue.pop();
                if (!seen.insert(next).second)
                {
                    continue;
                }
                r.totalWeight += weight;
                visit(r, next, edge);
                enqueue(next);
            }
        }
        r.summary = forestSummary(r);
        return r;
    }

    Result Kruskal::run(const Graph& g, int) const
    {
        const auto adj = adjacency(g);
        Result r;
        std::map<int, int> parent, rank;
        for (const auto& [v, unused] : adj)
        {
            parent[v] = v;
            rank[v] = 0;
        }
        std::function<int(int)> root = [&](int v)
        { return parent[v] == v ? v : parent[v] = root(parent[v]); };
        auto edges = g.edges;
        std::sort(edges.begin(), edges.end(), [](const Edge& a, const Edge& b)
                  { return std::tie(a.weight, a.id) < std::tie(b.weight, b.id); });
        r.components = static_cast<int>(adj.size());
        for (const auto& e : edges)
        {
            int a = root(e.a), b = root(e.b);
            if (a == b)
            {
                continue;
            }
            if (rank[a] < rank[b])
            {
                std::swap(a, b);
            }
            parent[b] = a;
            if (rank[a] == rank[b])
            {
                ++rank[a];
            }
            --r.components;
            r.selectedEdges.push_back(e.id);
            r.totalWeight += e.weight;
            r.steps.push_back(
                {e.a, e.id,
                 "Добавлено ребро #" + std::to_string(e.a) + " — #" + std::to_string(e.b)});
        }
        for (const auto& [v, unused] : adj)
        {
            r.order.push_back(v);
            r.steps.push_back({v, -1, "Вершина леса #" + std::to_string(v)});
        }
        r.summary = forestSummary(r);
        return r;
    }

    AlgorithmRegistry::AlgorithmRegistry()
    {
        add(std::make_unique<BreadthFirst>());
        add(std::make_unique<DepthFirst>());
        add(std::make_unique<Prim>());
        add(std::make_unique<Kruskal>());
    }

    void AlgorithmRegistry::add(std::unique_ptr<IGraphAlgorithm> algorithm)
    {
        if (!algorithm || find(algorithm->key()))
        {
            throw std::invalid_argument("Duplicate/null algorithm");
        }
        algorithms_.push_back(std::move(algorithm));
    }

    const IGraphAlgorithm* AlgorithmRegistry::find(const std::string& key) const
    {
        for (const auto& algorithm : algorithms_)
        {
            if (algorithm->key() == key)
            {
                return algorithm.get();
            }
        }
        return nullptr;
    }
}
