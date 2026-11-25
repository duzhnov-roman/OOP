#pragma once
#include <memory>
#include <string>
#include <vector>

namespace graph
{
    struct Edge
    {
        int id, a, b;
        double weight;
    };

    struct Graph
    {
        std::vector<int> vertices;
        std::vector<Edge> edges;
    };

    struct Step
    {
        int vertex = -1;
        int edge = -1;
        std::string description;
    };

    struct Result
    {
        std::vector<Step> steps;
        std::vector<int> order;
        std::vector<int> selectedEdges;
        double totalWeight = 0;
        int components = 0;
        std::string summary;
    };

    struct TraversalPath
    {
        std::vector<int> vertices;
        std::vector<int> edges;
        int length = -1;
    };

    TraversalPath traceTraversalPath(const Graph& graph, const Result& traversal, int start,
                                     int target);

    class IGraphAlgorithm
    {
      public:
        virtual ~IGraphAlgorithm() = default;
        virtual std::string key() const = 0;
        virtual std::string name() const = 0;
        virtual Result run(const Graph& graph, int start) const = 0;
    };

    class BreadthFirst final : public IGraphAlgorithm
    {
      public:
        std::string key() const override
        {
            return "bfs";
        }

        std::string name() const override
        {
            return "BFS — обход в ширину";
        }

        Result run(const Graph&, int) const override;
    };

    class DepthFirst final : public IGraphAlgorithm
    {
      public:
        std::string key() const override
        {
            return "dfs";
        }

        std::string name() const override
        {
            return "DFS — обход в глубину";
        }

        Result run(const Graph&, int) const override;
    };

    class Prim final : public IGraphAlgorithm
    {
      public:
        std::string key() const override
        {
            return "prim";
        }

        std::string name() const override
        {
            return "Прим — минимальный остовный лес";
        }

        Result run(const Graph&, int) const override;
    };

    class Kruskal final : public IGraphAlgorithm
    {
      public:
        std::string key() const override
        {
            return "kruskal";
        }

        std::string name() const override
        {
            return "Краскал — минимальный остовный лес";
        }

        Result run(const Graph&, int) const override;
    };

    class AlgorithmRegistry
    {
      public:
        AlgorithmRegistry();
        void add(std::unique_ptr<IGraphAlgorithm> algorithm);

        const std::vector<std::unique_ptr<IGraphAlgorithm>>& all() const
        {
            return algorithms_;
        }

        const IGraphAlgorithm* find(const std::string& key) const;

      private:
        std::vector<std::unique_ptr<IGraphAlgorithm>> algorithms_;
    };
}
