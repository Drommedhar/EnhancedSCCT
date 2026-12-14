"""The remake's one mapping between the game's space and glTF's.

The game (Unreal): left-handed, X forward, Y right, Z up, centimetres.
glTF: right-handed, Y up, metres. Blender imports glTF to Z up: there, Blender = (X, -Y, Z) / 100.

Every tool that goes between the two uses these functions, so the way back is exactly the way there.
"""
import numpy as np

SCALE = 0.01  # cm -> m


def ue_to_gltf_points(p):
    """(n, 3) game points -> glTF points."""
    p = np.asarray(p, dtype=np.float64)
    return np.stack([p[:, 0], p[:, 2], p[:, 1]], axis=1) * SCALE


def gltf_to_ue_points(q):
    q = np.asarray(q, dtype=np.float64)
    return np.stack([q[:, 0], q[:, 2], q[:, 1]], axis=1) / SCALE


def ue_to_gltf_dirs(n):
    n = np.asarray(n, dtype=np.float64)
    return np.stack([n[:, 0], n[:, 2], n[:, 1]], axis=1)


def gltf_to_ue_dirs(n):
    return ue_to_gltf_dirs(n)  # the swap of Y and Z is its own inverse


def flips_handedness():
    """Swapping two axes mirrors: triangle winding has to be reversed both ways."""
    return True
