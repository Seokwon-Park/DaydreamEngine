#pragma once

// 이 버퍼를 쓰는 셰이더는 메시를 그리는 패스로 취급된다
cbuffer World : register(b1)
{
    matrix world;
    matrix invTranspose;
};
