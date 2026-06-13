require("dotenv").config();
const express = require("express");
const AWS = require("aws-sdk");
const session = require("express-session");

const app = express();

app.use(express.json());
app.use(express.urlencoded({ extended: true }));

app.use(session({
  secret: "smartlock-secret",
  resave: false,
  saveUninitialized: true
}));

AWS.config.update({
  region: process.env.AWS_REGION,
  accessKeyId: process.env.AWS_ACCESS_KEY,
  secretAccessKey: process.env.AWS_SECRET_KEY,
  sessionToken: process.env.AWS_SESSION_TOKEN
});

const dynamo = new AWS.DynamoDB.DocumentClient();

// ===== LOGIN =====
app.get("/", (req, res) => {
  res.send(`
  <body style="background:#020617;color:white;display:flex;justify-content:center;align-items:center;height:100vh;font-family:sans-serif;">
    <form method="POST" action="/login" style="background:#0f172a;padding:30px;border-radius:12px;">
      <h2 style="text-align:center">🔐 LOGIN</h2>
      <input name="username" placeholder="Username" style="width:100%;padding:10px;margin-top:10px"><br>
      <input type="password" name="password" placeholder="Password" style="width:100%;padding:10px;margin-top:10px"><br>
      <button style="width:100%;margin-top:15px;padding:10px;background:#0ea5e9;border:none;color:white;border-radius:8px">Login</button>
    </form>
  </body>
  `);
});

app.post("/login", (req, res) => {
  const { username, password } = req.body;
  if (username === process.env.APP_USER && password === process.env.APP_PASS) {
    req.session.login = true;
    res.redirect("/dashboard");
  } else {
    res.send("Login gagal");
  }
});

// ===== DASHBOARD =====
app.get("/dashboard", (req, res) => {
  if (!req.session.login) return res.redirect("/");

  res.send(`
<!DOCTYPE html>
<html>
<head>
<style>
body { background:#020617;color:white;font-family:sans-serif;padding:20px; }
input,select,button { padding:8px;margin:5px; }
table { width:100%;margin-top:20px;border-collapse:collapse;background:#1e293b; }
th { background:#0ea5e9;padding:10px; }
td { padding:8px;text-align:center;border-bottom:1px solid #334155; }
.ok { color:#22c55e; }
.fail { color:#ef4444; }
.danger { color:#b91c1c; }
</style>
</head>

<body>

<h2>🔐 SMARTLOCK SYSTEM</h2>

<input id="search" placeholder="Cari nama / UID...">
<select id="filter">
  <option value="ALL">Semua</option>
  <option value="AKSES">Akses</option>
  <option value="SALAH">Salah</option>
  <option value="INTRUSION">Intrusion</option>
</select>

<button onclick="applyFilter()">Filter</button>
<button onclick="resetFilter()">Reset</button>

<table>
<thead>
<tr>
<th>ID</th>
<th>Nama</th>
<th>Status</th>
<th>Time</th>
<th>UID</th>
</tr>
</thead>
<tbody id="body"></tbody>
</table>

<script>

let allData = [];
let isFiltering = false;

// ===== LOAD =====
async function loadLogs(){
  try{
    const res = await fetch('/logs');
    const data = await res.json();
    allData = data;

    if(!isFiltering){
      renderData(data);
    }
  }catch(e){
    console.log("ERROR:", e);
  }
}

// ===== FILTER =====
function applyFilter(){
  isFiltering = true;
  
  const key = document.getElementById("search").value.toLowerCase();
  const filter = document.getElementById("filter").value;

  let filtered = allData.filter(d=>{
    let matchSearch =
      (d.nama || "").toLowerCase().includes(key) ||
      (d.uid || "").toLowerCase().includes(key);

    let matchFilter = true;

    if(filter=="AKSES") 
      matchFilter =
        d.status.includes("BUKA") ||
        d.status.includes("DITERIMA") ||
        d.status.includes("TUTUP");

    if(filter=="SALAH") matchFilter = d.status.includes("SALAH");
    if(filter=="INTRUSION") matchFilter = d.status.includes("INTRUSION");

    return matchSearch && matchFilter;
  });

  renderData(filtered);
}

// ===== RESET =====
function resetFilter(){
  document.getElementById("search").value = "";
  document.getElementById("filter").value = "ALL";
  isFiltering = false;
  renderData(allData);
}

// ===== RENDER =====
function renderData(data){
  const body = document.getElementById("body");
  body.innerHTML = "";

  data.forEach(d=>{
    let cls="fail";

    if(
      d.status.includes("BUKA") ||
      d.status.includes("DITERIMA") ||
      d.status.includes("TUTUP")
    ) cls="ok";

    if(d.status.includes("INTRUSION")) cls="danger";

    body.innerHTML += \`
    <tr>
      <td>\${d.id}</td>
      <td>\${d.nama}</td>
      <td class="\${cls}">\${d.status}</td>
      <td>\${d.time}</td>
      <td>\${d.uid}</td>
      </tr>\`;
  });
}

// ===== AUTO REFRESH CERDAS =====
setInterval(()=>{
  if(!isFiltering){
    loadLogs();
  }
},3000);

loadLogs();

</script>

</body>
</html>
  `);
});

// ===== LOGS =====
app.get("/logs", async (req, res) => {
  if (!req.session.login) return res.status(403).json([]);

  try {
    const logs = await dynamo.scan({
      TableName: process.env.TABLE_NAME
    }).promise();

    const users = await dynamo.scan({
      TableName: "Users"
          }).promise();

    const map = {};
    users.Items.forEach(u => {
      map[u.uid] = u.name;
    });

    const result = logs.Items.map(item => ({
      id: item.id || "-",
      nama: map[item.uid] || "Tidak Dikenal",
      status: item.status || "-",
      time: item.time || "",
      uid: item.uid || "-"
    }));

    result.sort((a,b)=> new Date(b.time) - new Date(a.time));

    res.json(result);

  } catch (err) {
    console.log("ERROR:", err);
    res.status(500).json([]);
  }
});

// ===== START =====
app.listen(process.env.PORT, () => {
  console.log("Server jalan di port", process.env.PORT);
});
