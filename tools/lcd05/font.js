// Original instrument alphabet. Match the 16 x 16 cells in Panel.h without
// embedding UTFT or relying on fonts installed on the computer.
const PanelFont = (() => {
  // Each byte is a row, most significant ink bit on the left. Seven cap
  // rows, five lower-case rows, and an optional eighth row for descenders.
  const alphabet = {
    A: "0c1221213f2121", B: "3e21213e21213e", C: "1e21202020211e",
    D: "3c22212121223c", E: "3f20203e20203f", F: "3f20203e202020",
    G: "1e21202721211f", H: "2121213f212121", I: "1f04040404041f",
    J: "0f02020202221c", K: "21222438242221", L: "2020202020203f",
    M: "41635549414141", N: "21312925232121", O: "1e21212121211e",
    P: "3e21213e202020", Q: "1e21212125221d", R: "3e21213e242221",
    S: "1f20201e01013e", T: "7f080808080808", U: "2121212121211e",
    V: "41412222141408", W: "41414949556341", X: "41221408142241",
    Y: "41221408080808", Z: "3f01020408103f",

    a: "00001e010f110f", b: "10101e1111111e", c: "00000f1010100f",
    d: "01010f1111110f", e: "00000e111f100f", f: "0304041f040404",
    g: "00000f11110f011e", h: "10101e11111111", i: "02000602020207",
    j: "0100030101010106", k: "101011121c1211", l: "06020202020201",
    m: "00007649494949", n: "00001e11111111", o: "00000e1111110e",
    p: "00001e11111e1010", q: "00000f11110f0101", r: "00001619101010",
    s: "00000f100e011e", t: "08081e08080906", u: "0000111111110f",
    v: "00001111110a04", w: "00004141494936", x: "0000110a040a11",
    y: "00001111110f011e", z: "00001f0204081f",

    0: "1e21232529311e", 1: "040c140404041f", 2: "1e2101020c103f",
    3: "3e01010e01013e", 4: "02060a12223f02", 5: "3f20203e01013e",
    6: "0e10203e21211e", 7: "3f010204080808", 8: "1e21211e21211e",
    9: "1e21211f01021c",

    " ": "", ".": "00000000000303", ",": "0000000000030102",
    ":": "00030300000303", ";": "0003030000030102", "-": "0000003f",
    "+": "0004041f0404", "/": "01010204081010", "\\": "10100804020101",
    "|": "01010101010101", "!": "01010101010001", "?": "0e110102040004",
    '"': "050505", "'": "010101", "(": "01020404040201", ")": "04020101010204",
    "[": "07040404040407", "]": "07010101010107", "{": "03020204020203",
    "}": "06020201020206", "<": "000204080402", ">": "000402010204",
    "=": "00001f001f", "_": "0000000000003f", "~": "00000019260000",
    "^": "040a11", "*": "0004150e1504", "\x60": "0201",
    "%": "31310204082323", "#": "12123f123f1212", "$": "040f140e051e04",
    "&": "0c12140815221d", "@": "1e212d2b2e201e"
  };

  // Bake horizontal strokes once. One extra pixel of ink joins diagonals
  // and keeps stems legible when the display is scaled down.
  const glyphs = Object.create(null);
  for (const [letter, bitmap] of Object.entries(alphabet)) {
    const rows = (bitmap.match(/../g) || []).map(pair => parseInt(pair, 16));
    const width = 32 - Math.clz32(Math.max(0, ...rows));
    const strokes = glyphs[letter] = [];
    rows.forEach((bits, row) => {
      let run = 0;
      for (let col = 0; col <= width; col++) {
        if (col < width && (bits & (1 << (width - col - 1)))) {
          run++;
        } else if (run) {
          strokes.push([8 - width + 2 * (col - run), row * 2, 2 * run + 1]);
          run = 0;
        }
      }
    });
  }

  function draw(ctx, text, x, y, color) {
    ctx.fillStyle = "#000000";
    ctx.fillRect(x, y, 16 * text.length, 16);
    ctx.fillStyle = color;
    for (let i = 0; i < text.length; i++) {
      for (const [dx, dy, w] of glyphs[text[i]] || glyphs["?"]) {
        ctx.fillRect(x + dx, y + dy, w, 2);
      }
      x += 16;
    }
  }
  return {draw};
})();
