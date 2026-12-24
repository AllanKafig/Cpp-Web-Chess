import { useEffect, useRef, useState } from "react";

const cppReady = window.initCppJs({ path: "/wasm" });

const IMG = {
    'P': "/assets/wp.svg", 'N': "/assets/wn.svg", 'B': "/assets/wb.svg",
    'R': "/assets/wr.svg", 'Q': "/assets/wq.svg", 'K': "/assets/wk.svg",
    'p': "/assets/bp.svg", 'n': "/assets/bn.svg", 'b': "/assets/bb.svg",
    'r': "/assets/br.svg", 'q': "/assets/bq.svg", 'k': "/assets/bk.svg",
  ' ': null
};

export default function App({ local = false, onMove, serverFen, myColor, hasTwoPlayers,
  onReset, serverGameOverMsg }) {
  const boardRef = useRef(null);
  const [board, setBoard] = useState(null);
  const [selected, setSelected] = useState(null);
  const [status, setStatus] = useState("initializing…");
  const [localGameOver, setLocalGameOver] = useState("");
  const [promotion, setPromotion] = useState(null);
  const [committedValue, setCommittedValue] = useState("");
  const gameOver = serverGameOverMsg || localGameOver;

  useEffect(() => () => {
    boardRef.current?.delete?.();
    boardRef.current = null;
  }, []);

  useEffect(() => {
    let alive = true;
    cppReady.then(({ WasmBoard }) => {
      if (!alive) return;
      if (!boardRef.current) {
        boardRef.current = new WasmBoard();
        boardRef.current.initializeBoard();
      }
      const instance = boardRef.current;
      if (serverFen) instance.parseFEN(serverFen);
      setBoard(instance);
      setSelected(null);
      setPromotion(null);
      setStatus(serverFen ? (serverFen.split(" ")[1] === "w" ? "White to move" : "Black to move") : "ready");
    }).catch(err => {
      if (alive) setStatus("Init failed: " + err.message);
    });
    return () => { alive = false; };
  }, [serverFen]);

  const size = 8;
  const light = "#ffffff";
  const dark = "#074b19ff";

  function getPiece(r, c) {
    return board ? String.fromCharCode(board.getPiece(r, c)) : " ";
  }

  function colorOf(piece) {
    if (piece === " ") return null;
    return piece === piece.toUpperCase() ? "W" : "B";
  }

  function finishMove() {
    const msg = board.consumeGameOver();
    setLocalGameOver(msg);
    onMove?.(board.getFEN(), msg);
  }

  function onCellClick(r, c) {
    if (!board || gameOver || promotion) return;
    const side = board.getFEN().split(" ")[1] === "w" ? "W" : "B";
    if (!local) {
      if (!myColor || myColor === "spectator") return setStatus("In spectator mode");
      if (!hasTwoPlayers) return setStatus("Waiting for opponent");
      if (myColor !== side) return setStatus("Not your turn");
    }

    const piece = getPiece(r, c);
    const color = colorOf(piece);
    if (!selected) {
      if (color === side) setSelected({ r, c });
      return;
    }

    const from = getPiece(selected.r, selected.c);
    if (color === side) {
      if (from.toUpperCase() === "K" && piece.toUpperCase() === "R") {
        board.castle(selected.r, selected.c, r, c);
        setSelected(null);
        finishMove();
      } else {
        setSelected({ r, c });
      }
      return;
    }

    board.movePiece(selected.r, selected.c, r, c);
    setSelected(null);
    const moved = getPiece(r, c);
    if ((moved === "P" && r === 7) || (moved === "p" && r === 0)) {
      setPromotion({ row: r, col: c, color: colorOf(moved) });
      return;
    }
    finishMove();
  }

  function handlePromotion(piece) {
    board.promotePawn(promotion.row, promotion.col, piece.charCodeAt(0));
    board.finalizeAfterPromotion(promotion.color);
    setPromotion(null);
    finishMove();
  }

  const cells = [];
  for (let r = 7; r >= 0; r--) {
    for (let c = 0; c < size; c++) {
      const isWhite = ((r + c) % 2) === 1;
      const piece = getPiece(r, c);
      const image = IMG[piece] || null;
      const isSelected = selected && selected.r === r && selected.c === c;

      cells.push(
        <div
          key={`${r}-${c}`}
          style={{
            position: "relative",
            backgroundColor: isWhite ? light : dark,
            outline: isSelected ? "3px solid #ffd54a" : "none",
          }}
          onClick={() => onCellClick(r, c)}
          title={`${r},${c} ${piece || ''}`}
        >
          {image && (
            <img
              src={image}
              alt={piece}
              style={{
                position: "absolute",
                inset: 0,
                margin: "auto",
                width: "85%",
                height: "85%",
                objectFit: "contain",
                pointerEvents: "none"
              }}
            />
          )}
        </div>
      );
    }
  }

  const fenInputBox = (
    <div>
      <input
        type="text"
        disabled={!board}
        onKeyDown={event => {
          if (event.key !== "Enter") return;
          const fen = event.currentTarget.value.trim();
          setCommittedValue(fen);
          setSelected(null);
          setStatus(board.parseFEN(fen) ? "FEN set successfully" : "Invalid FEN string");
        }}
        placeholder="Enter FEN"
      />
      <p>Committed value: {committedValue}</p>
    </div>
  );

  return (
  <div
    style={{
      position: "fixed",
      inset: 0,
      display: "flex",
      alignItems: "center",
      justifyContent: "center",
      background: "#1d1818ff",
      color: "#fff"
    }}
  >
    {/* Center column for FEN + board + status */}
    <div
      style={{
        display: "flex",
        flexDirection: "column", // stack vertically
        alignItems: "center",
        gap: 12
      }}
    >
      {/* FEN input on top */}
      <div>
        {fenInputBox}
      </div>

      {/* Board in the middle */}
      <div
        style={{
          width: "80vmin",
          height: "80vmin",
          display: "grid",
          gridTemplateColumns: `repeat(${size}, 1fr)`,
          gridTemplateRows: `repeat(${size}, 1fr)`
        }}
      >
        {cells}
      </div>

      {/* Status text below */}
      <pre style={{ margin: 0 }}>{status}</pre>
    </div>

    {/*Promotion overlay */}
    {promotion && (
      <div
        style = {{
          position: "fixed",
          inset: 0,
          background: "rgba(95, 110, 9, 0.6)",
          display: "grid",
          placeItems: "center",
          zIndex: 1000
        }}
      >
        <div
          style = {{
            background: "#222",
            color: "#fff",
            padding: 16,
            borderRadius: 8,
            textAlign: "center",
            minWidth: 240,
          }}
        >
          <p>
            {promotion.color === "W" ? "White" : "Black"} pawn promotion at (
            {promotion.row},{promotion.col})
          </p>
          <div style={{ display: "flex", gap: 8, justifyContent: "center" }}>
            {['N', 'B', 'R', 'Q'].map((p) => (
              <button
                key={p}
                onClick={() => handlePromotion(p)}
              >
                {p}
              </button>
            ))}
          </div>
        </div>
      </div>
    )}


    {gameOver && (
      <div
        style={{
          position: "fixed",
          inset: 0,
          background: "rgba(0,0,0,.6)",
          display: "grid",
          placeItems: "center",
          zIndex: 9999
        }}
      >
        <div
          style={{
            background: "#222",
            color: "#fff",
            padding: 24,
            borderRadius: 12,
            minWidth: 320,
            textAlign: "center",
            boxShadow: "0 10px 30px rgba(0,0,0,.5)"
          }}
        >
          <h2 style={{ margin: "0 0 8px" }}>{gameOver}</h2>
          <p style={{ margin: "0 0 16px", opacity: 0.8 }}>Game ended.</p>
          <button
            onClick={onReset}
            style={{
              padding: "8px 16px",
              borderRadius: 8,
              cursor: "pointer"
            }}
          >
            Reset board
          </button>
        </div>
      </div>
    )}
  </div>
);

}
