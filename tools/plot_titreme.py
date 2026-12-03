"""Robotta olculen titreme (stat komutu, 2026-12-03) -> docs/img/titreme_robot.png"""
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

# (ayar: olu bolge carpani, cikis suzgeci Hz, egim hizi kazanci carpani) -> egim hizi RMS (deg/s)
veri = [
    ("1, 0, 1  (ilk hal)", 56.2),
    ("1, 25, 1", 45.1),
    ("0.5, 20, 0.65", 21.5),
    ("0.3, 20, 0.6", 16.5),
    ("0.3, 15, 0.65  (tarama)", 10.0),
    ("0.3, 15, 0.65  (sakin dururken)", 4.8),
]
etiket, deger = zip(*veri)
fig, ax = plt.subplots(figsize=(8, 3.4))
renk = ["#c8553d"] + ["#8a9bb0"] * 3 + ["#2a9d8f", "#1b6f65"]
ax.barh(range(len(veri)), deger, color=renk)
ax.set_yticks(range(len(veri)), etiket)
ax.invert_yaxis()
for i, d in enumerate(deger):
    ax.text(d + 0.8, i, f"{d:.1f}", va="center", fontsize=9)
ax.set_xlabel("egim hizi RMS (deg/s)  -  dusuk = daha sakin")
ax.set_title("Gercek robotta titreme: 56 -> 4.8 deg/s")
ax.spines[["top", "right"]].set_visible(False)
fig.tight_layout()
fig.savefig("docs/img/titreme_robot.png", dpi=130)
