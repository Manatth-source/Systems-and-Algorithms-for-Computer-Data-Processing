#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "GraphConcepts.h"
#include "Traversal.h"

namespace core
{

template <Graph G>
struct BipartiteResult
{
    bool isBipartite = true;
    std::vector<std::int8_t> color;

    std::vector<typename G::Vertex> oddCycle;
};


namespace detail
{

template <Graph G>
class BipartiteVisitor {
public:
    using Vertex = typename G::Vertex;

    explicit BipartiteVisitor(const G& g)
        : g_(g)
        , color_(g.vertexCount(), -1)
        , depth_(g.vertexCount(), 0)
        , parent_(g.vertexCount())
    {}

    Action onDiscover(const Vertex& v, const std::optional<Vertex>& parent)
    {
        const std::size_t i = g_.indexOf(v);
        if (parent)
        {
            const std::size_t p = g_.indexOf(*parent);
            color_[i] = static_cast<int8_t>(1 - color_[p]);
            depth_[i] = depth_[p] + 1;
            parent_[i] = parent;
        }
        else
            color_[i] = 0;

        return Action::Continue;
    }

    Action onVisitedEdge(const Vertex& u, const Vertex& v)
    {
        if (color_[g_.indexOf(u)] != color_[g_.indexOf(v)]) return Action::Continue;

        conflict_.emplace(u, v);
        return Action::Stop;
    }

    BipartiteResult<G> takeResult()
    {
        BipartiteResult<G> result;
        if (conflict_)
        {
            result.isBipartite = false;
            result.oddCycle = buildCycle(conflict_->first, conflict_->second);
        }
        result.color = std::move(color_);
        return result;
    }

private:
    std::vector<Vertex> buildCycle(Vertex a, Vertex b) const
    {
        std::vector<Vertex> left;
        std::vector<Vertex> right;
        while (depth(a) > depth(b))
        {
            left.push_back(a);
            a = parent(a);
        }
        while (depth(b) > depth(a))
        {
            right.push_back(b);
            b = parent(b);
        }
        while (g_.indexOf(a) != g_.indexOf(b))
        {
            left.push_back(a);
            right.push_back(b);
            a = parent(a);
            b = parent(b);
        }
        left.push_back(a);
        left.insert(left.end(), right.rbegin(), right.rend());
        return left;
    }

    int depth(const Vertex& v) const { return depth_[g_.indexOf(v)]; }
    Vertex parent(const Vertex& v) const { return *parent_[g_.indexOf(v)]; }

    const G& g_;
    std::vector<int8_t> color_;
    std::vector<int> depth_;
    std::vector<std::optional<Vertex>> parent_;
    std::optional<std::pair<Vertex, Vertex>> conflict_;
};

}  // namespace detail


template <Graph G>
BipartiteResult<G> checkBipartite(const G& g, const GraphTraversal<G>& traversal)
{
    detail::BipartiteVisitor<G> visitor(g);
    traversal.run(g, visitor);
    return visitor.takeResult();
}

}  // namespace core
