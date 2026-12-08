# Potential Algorithms

BFS and DFS

Breadth-First Search explores all cells at distance 1, then distance 2, and so on. It uses a queue (FIFO) and guarantees the shortest path on an unweighted grid because it visits closer cells first.

Depth-First Search follows one branch as far as possible before backtracking. It uses a stack (LIFO). It finds a path but not necessarily the shortest one, and may explore far more cells than needed.

Both run in O(V + E) time where V is the number of cells and E is the number of edges.

Dijkstra's Algorithm

Dijkstra's algorithm explores cells in order of increasing total cost from the start. It uses a priority queue to always process the cheapest unvisited cell next.

On an unweighted grid (all costs = 1), Dijkstra behaves identically to BFS. The difference appears when cells have different weights, Dijkstra finds the path with the minimum total cost.

Time complexity is O((V + E) log V) with a priority queue. It always finishes the cheapest cell next, so it finds the optimal path as long as no cost is negative.

A* Search

A* combines Dijkstra's exact cost tracking with a heuristic estimate of the remaining distance. It evaluates cells by f(n) = g(n) + h(n), where g is the cost so far and h is the heuristic.

With an admissible heuristic (one that never overestimates), A* is guaranteed to find the shortest path. Manhattan distance is the standard admissible heuristic for 4-directional grids.

A* typically explores far fewer cells than Dijkstra or BFS because the heuristic guides it toward the goal. This makes it the go-to algorithm for game AI and robotics.

From: https://livephysics.com/tools/pathfinding-visualizer/

# A* Search Algorithm

1.  Initialize the open list
2.  Initialize the closed list
    put the starting node on the open 
    list (you can leave its f at zero)
3.  while the open list is not empty
    a) find the node with the least f on 
       the open list, call it "q"
    b) pop q off the open list

    c) generate q's 4 successors and set their 
       parents to q. (4 because movement allowed is only up/down, left/right)

    d) for each successor
        i) if successor is the goal, stop search

        ii) else, compute both g and h for successor
          successor.g = q.g + distance between 
                              successor and q
          successor.h = distance from goal to 
          successor (This can be done using many 
          ways, we will discuss three heuristics- 
          Manhattan, Diagonal and Euclidean 
          Heuristics)

          successor.f = successor.g + successor.h
        iii) if a node with the same position as 
            successor is in the OPEN list which has a 
           lower f than successor, skip this successor
        iV) if a node with the same position as 
            successor  is in the CLOSED list which has
            a lower f than successor, skip this successor
            otherwise, add  the node to the open list
     end (for loop)

    e) push q on the closed list
    end (while loop)

From: https://www.geeksforgeeks.org/dsa/a-search-algorithm/
