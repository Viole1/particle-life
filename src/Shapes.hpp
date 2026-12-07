#pragma once
#include <string>
#include <vector>

namespace gt {

int shapeCount();
const char* shapeName(int id, bool russian = false);
int shapeIdByName(const std::string& name);  // -1 if there is no such shape

// A "where to move" field: for each point of the plane it stores the vector to the nearest point of the shape outline.
// The shape is defined in local coordinates where its radius is roughly 1, so the field is computed once
// per shape, while size, rotation and position are applied when sampling.
class ShapeField {
public:
    static constexpr int kGrid = 128;
    static constexpr float kExtent = 1.6f;

    void build(int shapeId);
    int builtId() const { return id_; }

    // vx, vy - vector from (x, y) to the nearest outline point; inside ∈ [0, 1] - "inside the closed outline".
    void sample(float x, float y, float& vx, float& vy, float& inside) const;

private:
    struct Node {
        float vx, vy, inside;
    };
    std::vector<Node> grid_;
    int id_ = -1;
};

}  // namespace gt
