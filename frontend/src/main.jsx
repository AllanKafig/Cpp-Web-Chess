import React from "react";
import ReactDOM from "react-dom/client";
import Game from "./game.jsx";
import App from "./app.jsx";

const local = new URLSearchParams(window.location.search).has("local");

ReactDOM.createRoot(document.getElementById("root")).render(
  <React.StrictMode>
    {local ? <App local onReset={() => window.location.reload()} /> : <Game />}
  </React.StrictMode>
);
