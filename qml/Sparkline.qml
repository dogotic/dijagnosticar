import QtQuick

// Small line graph of the recent values of one parameter.
Canvas {
    id: canvas
    property var values: []
    property real rangeMin: 0
    property real rangeMax: 100
    property color lineColor: "#26a69a"

    onValuesChanged: requestPaint()
    onWidthChanged: requestPaint()

    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        const n = values.length
        if (n < 2)
            return

        // Scale to the data, but never tighter than 5 % of the nominal range,
        // so a constant value does not turn sensor noise into a sawtooth.
        let lo = Math.min(...values), hi = Math.max(...values)
        const minSpan = (rangeMax - rangeMin) * 0.05
        if (hi - lo < minSpan) {
            const mid = (hi + lo) / 2
            lo = mid - minSpan / 2
            hi = mid + minSpan / 2
        }
        const pad = 2
        const h = height - 2 * pad
        const step = width / (n - 1)

        ctx.lineWidth = 2
        ctx.strokeStyle = lineColor
        ctx.beginPath()
        for (let i = 0; i < n; ++i) {
            const y = pad + h - (values[i] - lo) / (hi - lo) * h
            if (i === 0)
                ctx.moveTo(0, y)
            else
                ctx.lineTo(i * step, y)
        }
        ctx.stroke()
    }
}
