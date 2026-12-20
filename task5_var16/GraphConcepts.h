#pragma once

#include <concepts>
#include <cstddef>
#include <optional>
#include <ranges>
#include <utility>
#include <vector>


namespace core
{

struct GraphTagType {};

template <class G>
inline constexpr bool enableGraph = requires { typename G::GraphTag; };


template <class G>
concept Graph =
    enableGraph<G> &&
    requires(const G& g, const typename G::Vertex& v)
    {
        { g.vertexCount() } -> std::convertible_to<std::size_t>;
        { g.indexOf(v) } -> std::convertible_to<std::size_t>;
        { g.vertices() } -> std::ranges::forward_range;
        { g.neighbors(v) } -> std::ranges::forward_range;
    } &&
    std::convertible_to<
        std::ranges::range_value_t<decltype(std::declval<const G&>().vertices())>,
        typename G::Vertex> &&
    std::convertible_to<
        std::ranges::range_value_t<decltype(std::declval<const G&>().neighbors(
            std::declval<const typename G::Vertex&>()))>,
        typename G::Vertex>;


enum class Action
{
    Continue,
    Stop
};


template <class Vis, class G>
concept TraversalVisitor =
    Graph<G> &&
    requires(Vis& vis, const typename G::Vertex& v,
             const std::optional<typename G::Vertex>& parent)
    {
        { vis.onDiscover(v, parent) } -> std::same_as<Action>;
        { vis.onVisitedEdge(v, v) } -> std::same_as<Action>;
    };


template <class O, class G>
concept VertexOrder =
    Graph<G> &&
    requires(const O& o, const G& g)
    {
        { o.order(g) } -> std::convertible_to<std::vector<typename G::Vertex>>;
    };

}  // namespace core
