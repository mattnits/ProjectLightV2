#version 460 core

layout(location = 0) in vec3 v_Color;

layout(location = 0) out vec4 o_Color;
layout(location = 1) out uint o_PickingID;

uniform uint u_PickingID;

void main() {
    o_Color = vec4(v_Color, 1.0);
    o_PickingID = u_PickingID;
}