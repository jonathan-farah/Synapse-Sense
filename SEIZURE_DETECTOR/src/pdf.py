from pathlib import Path

from matplotlib.backends.backend_pdf import PdfPages
from matplotlib.patches import FancyBboxPatch
import matplotlib.pyplot as plt


ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / "SynapSense_Device_Guide.pdf"


def section(ax, x, y, width, height, title, body, accent):
    card = FancyBboxPatch(
        (x, y),
        width,
        height,
        boxstyle="round,pad=0.012,rounding_size=0.015",
        facecolor="#f8fafc",
        edgecolor="#cbd5e1",
        linewidth=0.8,
    )
    ax.add_patch(card)
    ax.add_patch(
        FancyBboxPatch(
            (x, y + height - 0.055),
            width,
            0.055,
            boxstyle="round,pad=0.0,rounding_size=0.015",
            facecolor=accent,
            edgecolor=accent,
            linewidth=0,
        )
    )
    ax.text(
        x + 0.028,
        y + height - 0.034,
        title,
        ha="left",
        va="center",
        fontsize=10.5,
        fontweight="bold",
        color="#111827",
    )
    ax.text(
        x + 0.028,
        y + height - 0.073,
        body,
        ha="left",
        va="top",
        fontsize=8.25,
        color="#273244",
        linespacing=1.35,
        wrap=True,
    )


def build_pdf():
    with PdfPages(OUTPUT) as pdf:
        fig = plt.figure(figsize=(8.5, 11), facecolor="white")
        ax = fig.add_axes([0, 0, 1, 1])
        ax.set_xlim(0, 1)
        ax.set_ylim(0, 1)
        ax.axis("off")

        ax.add_patch(
            FancyBboxPatch(
                (0, 0.875),
                1,
                0.125,
                boxstyle="square,pad=0",
                facecolor="#12324a",
                edgecolor="none",
            )
        )
        ax.text(
            0.055,
            0.945,
            "SYNAPSENSE",
            color="white",
            fontsize=21,
            fontweight="bold",
            ha="left",
            va="center",
        )
        ax.text(
            0.055,
            0.907,
            "One-page guide to the motion detector",
            color="#dbeafe",
            fontsize=10.5,
            ha="left",
            va="center",
        )

        ax.text(
            0.055,
            0.845,
            "What the device detects",
            fontsize=14,
            fontweight="bold",
            color="#12324a",
            ha="left",
        )
        ax.text(
            0.055,
            0.817,
            (
                "SynapSense is aimed at the repeated wrist movement often expected "
                "during the clonic phase of a generalized tonic-clonic seizure. The "
                "firmware does not identify a seizure. It identifies one specific "
                "rhythmic-motion pattern: strong 3–12 Hz movement measured by both "
                "sensors. The tonic phase may be missed because stiffening can produce "
                "little motion."
            ),
            fontsize=9.4,
            color="#273244",
            ha="left",
            va="top",
            linespacing=1.35,
        )

        section(
            ax,
            0.055,
            0.525,
            0.43,
            0.245,
            "1  Measure movement",
            (
                "The XIAO nRF52840 Sense samples its LSM6DS3TR-C "
                "accelerometer and gyroscope about 52 times per "
                "second.\n\n"
                "The three axes from each sensor are combined into "
                "movement magnitude. A sample is rejected if a sensor "
                "is close to its limit."
            ),
            "#38bdf8",
        )
        section(
            ax,
            0.515,
            0.525,
            0.43,
            0.245,
            "2  Find the rhythm",
            (
                "The firmware collects 128 samples, or about 2.46 "
                "seconds, in separate real and imaginary FFT vectors.\n\n"
                "A Hann window and ArduinoFFT convert the data from "
                "movement over time into frequency. The strongest "
                "non-DC frequency is selected for each sensor."
            ),
            "#a78bfa",
        )
        section(
            ax,
            0.055,
            0.325,
            0.43,
            0.165,
            "3  Check the rule",
            (
                "One window must have both peak frequencies between "
                "3 and 12 Hz, with variation around the mean of at "
                "least 0.15 g for acceleration magnitude and at least "
                "25 degrees per second for gyroscope magnitude.\n\n"
                "The two peaks must agree within 0.8 Hz, each must be "
                "at least four times its average spectrum, and the same "
                "rule must pass in two consecutive windows."
            ),
            "#f59e0b",
        )
        section(
            ax,
            0.515,
            0.325,
            0.43,
            0.165,
            "4  Report the result",
            (
                "On a confirmed pattern, the red LED starts a three-second blink "
                "period. Every valid window is printed over USB serial. "
                "Bluetooth sends the frequency, RMS-variation, and "
                "possible-pattern result only while a phone is subscribed."
            ),
            "#34d399",
        )

        ax.text(
            0.055,
            0.287,
            "How to use it",
            fontsize=14,
            fontweight="bold",
            color="#12324a",
            ha="left",
        )
        steps = [
            "Connect the XIAO nRF52840 Sense by USB and upload the PlatformIO firmware.",
            "Open a 115200-baud serial monitor to check that the IMU is ready and samples are arriving.",
            "In nRF Connect, connect to XIAO-SYNAP-SENSOR and enable notifications on the motion characteristic.",
            "Wear or move the board consistently. Review the serial result, BLE statistics, and red LED together.",
        ]
        for index, text in enumerate(steps, start=1):
            y = 0.248 - (index - 1) * 0.038
            ax.text(
                0.06,
                y,
                str(index),
                ha="center",
                va="center",
                fontsize=8.5,
                fontweight="bold",
                color="white",
                bbox=dict(boxstyle="circle,pad=0.32", fc="#12324a", ec="none"),
            )
            ax.text(
                0.087,
                y,
                text,
                ha="left",
                va="center",
                fontsize=8.4,
                color="#273244",
            )

        ax.add_patch(
            FancyBboxPatch(
                (0.055, 0.042),
                0.89,
                0.071,
                boxstyle="round,pad=0.012,rounding_size=0.012",
                facecolor="#fff7ed",
                edgecolor="#fb923c",
                linewidth=0.9,
            )
        )
        ax.text(
            0.075,
            0.089,
            "IMPORTANT",
            fontsize=9,
            fontweight="bold",
            color="#9a3412",
            va="center",
        )
        ax.text(
            0.175,
            0.089,
            (
                "This is an engineering prototype, not a validated seizure detector. The stricter "
                "rule reduces but does not eliminate false matches from shaking, running, or other "
                "rhythmic motion. Tonic or subtle events can be missed. Validate it with properly "
                "labeled, consented data. Do not use it for diagnosis or emergency decisions."
            ),
            fontsize=7.8,
            color="#7c2d12",
            va="center",
            linespacing=1.25,
            wrap=True,
        )
        ax.text(
            0.945,
            0.018,
            "SynapSense • XIAO nRF52840 Sense • Experimental prototype",
            ha="right",
            va="bottom",
            fontsize=6.8,
            color="#64748b",
        )

        pdf.savefig(fig)
        plt.close(fig)


if __name__ == "__main__":
    build_pdf()
    print(OUTPUT)
