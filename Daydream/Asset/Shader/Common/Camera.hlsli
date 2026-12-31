#pragma once

cbuffer Camera : register(b0)
{
    matrix view;
    matrix projection;
    matrix viewProjection;
};
