#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <vector>

#include "Frontiers.h"
#include "GraphConcepts.h"

namespace core
{

template <class V>
struct FrontierEntry
{
    V vertex;
    std::optional<V> parent;
};


template <class G>
using VertexFrontier = ICandidates<FrontierEntry<typename G::Vertex>>;



template <Graph G>
class GraphTraversal
{
public:
    virtual ~GraphTraversal() = default;

    template <TraversalVisitor<G> Vis>
    Action run(const G& g, Vis& visitor) const
    {
        const std::unique_ptr<VertexFrontier<G>> candidates = createFrontier();
        std::vector<char> visited(g.vertexCount(), 0);

        for (const auto& start : g.vertices())
        {
            if (visited[g.indexOf(start)]) continue;

            if (runFrom(g, start, visitor, *candidates, visited) == Action::Stop) return Action::Stop;
        }
        return Action::Continue;
    }

protected:
    virtual std::unique_ptr<VertexFrontier<G>> createFrontier() const = 0;

private:
    using Vertex = typename G::Vertex;
    using Entry = FrontierEntry<Vertex>;

    template <TraversalVisitor<G> Vis>
    static Action runFrom(const G& g, const Vertex& start, Vis& visitor, VertexFrontier<G>& candidates, std::vector<char>& visited)
    {
        candidates.push(Entry{start, std::nullopt});

        while (!candidates.empty())
        {
            Entry current = candidates.pop();

            const std::size_t ci = g.indexOf(current.vertex);
            if (visited[ci]) continue;
            visited[ci] = 1;

            if (visitor.onDiscover(current.vertex, current.parent) == Action::Stop) return Action::Stop;

            for (const auto& next : g.neighbors(current.vertex))
            {
                if (visited[g.indexOf(next)])
                {
                    if (visitor.onVisitedEdge(current.vertex, next) == Action::Stop) return Action::Stop;
                }
                else
                {
                    candidates.push(Entry{next, std::optional<Vertex>(current.vertex)});
                }
            }
        }
        return Action::Continue;
    }
};



template <Graph G>
class Bfs final : public GraphTraversal<G>
{
protected:
    std::unique_ptr<VertexFrontier<G>> createFrontier() const override
    {
        return std::make_unique<FifoFrontier<FrontierEntry<typename G::Vertex>>>();
    }
};


template <Graph G>
class Dfs final : public GraphTraversal<G>
{
protected:
    std::unique_ptr<VertexFrontier<G>> createFrontier() const override
    {
        return std::make_unique<LifoFrontier<FrontierEntry<typename G::Vertex>>>();
    }
};

}  // namespace core
