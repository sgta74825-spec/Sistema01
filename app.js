import { createClient } from "https://cdn.jsdelivr.net/npm/@supabase/supabase-js@2/+esm";

const $ = (selector, root = document) => root.querySelector(selector);
const $$ = (selector, root = document) => [...root.querySelectorAll(selector)];
const config = window.SUPABASE_CONFIG || {};
const hasConfig = typeof config.url === "string"
  && config.url.startsWith("https://")
  && typeof config.anonKey === "string"
  && config.anonKey.length > 20;
const localPreviewAvailable = !hasConfig && ["localhost", "127.0.0.1"].includes(window.location.hostname);
const localPreviewUser = { username: "admin", password: "1234" };
const localDemoStorageKey = "compras-unev-demo-data-v1";

let supabase = null;
let currentUser = null;
let activeUserId = null;
let registrationInProgress = false;
let providerLoginInProgress = false;
let signupPhase = "credentials";
let activationPhase = "email";
let recoveryPhase = "request";
let authCallbackType = new URLSearchParams(window.location.hash.slice(1)).get("type")
  || new URLSearchParams(window.location.search).get("type");
let isDemoMode = false;
let editingSupplierId = null;
let editingProductId = null;
let data = { suppliers: [], products: [], orders: [] };
let messageTimer = null;
let currentPage = "dashboard";
const pageScrollPositions = new Map();

const demoData = {
  suppliers: [
    { id: 9001, company: "Suministros del Caribe", rnc: "DEMO-001", contact: "Contacto de ejemplo", phone: "809-555-0101" },
    { id: 9002, company: "Tecnología Central", rnc: "DEMO-002", contact: "Contacto de ejemplo", phone: "809-555-0102" },
    { id: 9003, company: "Papelería del Norte", rnc: "DEMO-003", contact: "Contacto de ejemplo", phone: "809-555-0103" }
  ],
  products: [
    { id: 9101, code: "PAP-001", name: "Papel bond carta", unit_cost: 240, stock: 38 },
    { id: 9102, code: "TEC-004", name: "Laptop de oficina", unit_cost: 32000, stock: 5 },
    { id: 9103, code: "TON-002", name: "Tóner negro", unit_cost: 1850, stock: 11 }
  ],
  orders: [
    {
      id: 9201, code: "OC-DEMO-001", supplier_id: 9001, subtotal: 3600, itbis: 648, total: 4248, status: "Recibida",
      supplier: { company: "Suministros del Caribe" },
      items: [{ product_id: 9101, quantity: 15, unit_cost: 240, product: { name: "Papel bond carta", code: "PAP-001" } }]
    },
    {
      id: 9202, code: "OC-DEMO-002", supplier_id: 9002, subtotal: 64000, itbis: 11520, total: 75520, status: "Pendiente",
      supplier: { company: "Tecnología Central" },
      items: [{ product_id: 9102, quantity: 2, unit_cost: 32000, product: { name: "Laptop de oficina", code: "TEC-004" } }]
    },
    {
      id: 9203, code: "OC-DEMO-003", supplier_id: 9003, subtotal: 5550, itbis: 999, total: 6549, status: "Cancelada",
      supplier: { company: "Papelería del Norte" },
      items: [{ product_id: 9103, quantity: 3, unit_cost: 1850, product: { name: "Tóner negro", code: "TON-002" } }]
    }
  ]
};

function copyDemoData(source) {
  return JSON.parse(JSON.stringify(source));
}

function loadLocalDemoData() {
  const saved = window.localStorage.getItem(localDemoStorageKey);
  if (!saved) return copyDemoData(demoData);
  const parsed = JSON.parse(saved);
  if (!parsed || !Array.isArray(parsed.suppliers) || !Array.isArray(parsed.products) || !Array.isArray(parsed.orders)) {
    throw new Error("Los datos guardados no tienen el formato esperado. Restablece los datos de prueba.");
  }
  return parsed;
}

function commitDemoData(nextData, message) {
  try {
    window.localStorage.setItem(localDemoStorageKey, JSON.stringify(nextData));
  } catch (error) {
    showAppMessage(`No se guardaron los cambios en este navegador: ${error.message}`, "error");
    return false;
  }
  data = nextData;
  renderAll();
  showAppMessage(message);
  return true;
}

function nextDemoId(items) {
  return Math.max(1000, ...items.map(item => Number(item.id) || 0)) + 1;
}

const pageInfo = {
  dashboard: ["Centro de abastecimiento", "Seguimiento de compras, proveedores y existencias."],
  suppliers: ["Proveedores", "Directorio de empresas y contactos."],
  products: ["Productos", "Catálogo y control de existencias."],
  orders: ["Órdenes de compra", "Generación y seguimiento de órdenes."],
  receiving: ["Recepción de mercancía", "Control de recepción y actualización de inventario."],
  reports: ["Reportes", "Compras y participación por proveedor."]
};

function money(value) {
  const amount = Number(value);
  return `RD$ ${Number.isFinite(amount) ? amount.toLocaleString("es-DO", { minimumFractionDigits: 2, maximumFractionDigits: 2 }) : "0.00"}`;
}

function makeCell(value, className = "") {
  const cell = document.createElement("td");
  cell.textContent = value == null ? "" : String(value);
  if (className) cell.className = className;
  return cell;
}

function makeAction(label, action, id) {
  const button = document.createElement("button");
  button.type = "button";
  button.className = "table-action";
  button.dataset.action = action;
  button.dataset.id = String(id);
  button.textContent = label;
  return button;
}

function setRows(tbody, rows, emptyElement) {
  tbody.replaceChildren(...rows);
  emptyElement.hidden = rows.length > 0;
}

function setMessage(element, text, kind = "") {
  element.textContent = text;
  element.className = kind ? `form-message ${kind}` : "form-message";
}

function showAppMessage(text, kind = "") {
  const element = $("#app-message");
  element.textContent = text;
  element.className = `app-message${kind ? ` ${kind}` : ""}`;
  element.hidden = false;
  window.clearTimeout(messageTimer);
  messageTimer = window.setTimeout(() => { element.hidden = true; }, 6500);
}

function setBusy(button, busy, busyText = "Guardando...") {
  if (busy) {
    button.dataset.originalText = button.textContent;
    button.dataset.busyText = busyText;
    button.disabled = true;
    button.textContent = busyText;
  } else {
    button.disabled = false;
    if (button.textContent === button.dataset.busyText && button.dataset.originalText) {
      button.textContent = button.dataset.originalText;
    }
    delete button.dataset.originalText;
    delete button.dataset.busyText;
  }
}

function showPage(name) {
  const info = pageInfo[name];
  if (!info) return;
  const changingPage = currentPage !== name;
  if (changingPage) pageScrollPositions.set(currentPage, window.scrollY);
  $$(".page-section").forEach(section => { section.hidden = section.id !== `page-${name}`; });
  $$(".nav-link").forEach(link => {
    const active = link.dataset.page === name;
    link.classList.toggle("active", active);
    if (active) link.setAttribute("aria-current", "page");
    else link.removeAttribute("aria-current");
  });
  currentPage = name;
  $("#page-title").textContent = info[0];
  $("#page-subtitle").textContent = info[1];
  if (changingPage) window.scrollTo(0, pageScrollPositions.get(name) || 0);
}

function setDemoMode(enabled) {
  isDemoMode = enabled;
  $("#app-screen").classList.toggle("demo-mode", enabled);
  $("#demo-notice").hidden = !enabled;
  $("#sidebar-status-label").textContent = enabled ? "Datos de ejemplo" : "Datos sincronizados";
  $("#system-status-label").textContent = enabled ? "VISTA DEMO" : "SISTEMA ACTIVO";
  $("#logout-button").innerHTML = enabled
    ? '<span aria-hidden="true">↪</span> Salir de la vista previa'
    : '<span aria-hidden="true">↪</span> Cerrar sesión';
}

function closeAccountMenu(restoreFocus = false) {
  const menu = $("#account-menu");
  const toggle = $("#account-menu-toggle");
  if (!menu || !toggle) return;
  menu.hidden = true;
  toggle.setAttribute("aria-expanded", "false");
  if (restoreFocus) toggle.focus();
}

function showLogin() {
  closeAccountMenu();
  currentPage = "dashboard";
  pageScrollPositions.clear();
  window.scrollTo(0, 0);
  setDemoMode(false);
  currentUser = null;
  activeUserId = null;
  data = { suppliers: [], products: [], orders: [] };
  $("#app-screen").hidden = true;
  $("#login-screen").hidden = false;
  $("#login-password").value = "";
  if (localPreviewAvailable) {
    $("#login-email").value = localPreviewUser.username;
    $("#login-password").value = localPreviewUser.password;
  }
  const audio = $("#login-audio");
  audio.pause();
  audio.currentTime = 0;
  updateMusicButton(false);
}

function updateMusicButton(playing) {
  $$("#music-toggle, #app-music-toggle").forEach(toggle => {
    toggle.setAttribute("aria-pressed", String(playing));
    toggle.innerHTML = playing ? '♫ <span>Música activada</span>' : '♫ <span>Música</span>';
  });
}

async function playLoginMusic() {
  const audio = $("#login-audio");
  const volume = Number($("#music-volume").value);
  if (volume === 0) {
    const message = $("#app-screen").hidden ? $("#login-message") : null;
    if (message) setMessage(message, "Sube el control de volumen para escuchar la música.", "info");
    else showAppMessage("Sube el control de volumen para escuchar la música.", "info");
    return;
  }
  audio.volume = volume / 100;
  try {
    await audio.play();
    updateMusicButton(true);
  } catch (error) {
    updateMusicButton(false);
    const message = $("#app-screen").hidden ? $("#login-message") : null;
    if (message) setMessage(message, `No se pudo reproducir la música: ${error.message}`, "");
    else showAppMessage(`No se pudo reproducir la música: ${error.message}`, "error");
  }
}

function getUserDisplayName(user) {
  const metadata = user?.user_metadata || {};
  const profileName = [metadata.full_name, metadata.name, metadata.given_name]
    .find(value => typeof value === "string" && value.trim());
  if (profileName) return profileName.trim();
  const email = typeof user?.email === "string" ? user.email.trim() : "";
  return email.includes("@") ? email.slice(0, email.lastIndexOf("@")) : email || "Usuario";
}

function showAuthenticated(user) {
  closeAccountMenu();
  currentUser = user;
  $("#login-screen").hidden = true;
  $("#app-screen").hidden = false;
  const displayName = getUserDisplayName(user);
  $("#user-name").textContent = displayName;
  $(".user-avatar").textContent = displayName.charAt(0).toLocaleUpperCase("es") || "U";
  $("#account-menu-toggle").setAttribute("aria-label", `Opciones de cuenta de ${displayName}`);
  if (user.email && user.email !== displayName) $("#account-menu-toggle").title = user.email;
  else $("#account-menu-toggle").removeAttribute("title");
  updateMusicButton(!$("#login-audio").paused);
}

function enterLocalPreview() {
  if (!localPreviewAvailable) return;
  try {
    data = loadLocalDemoData();
  } catch (error) {
    setMessage($("#login-message"), `No se pudieron cargar los datos de prueba: ${error.message}`, "");
    return;
  }
  showAuthenticated({ email: "Vista previa local" });
  renderAll();
  showPage("dashboard");
  setDemoMode(true);
}

function explainError(error, context) {
  if (error?.code === "23505") return "Ese código o RNC ya está registrado.";
  if (error?.code === "23503") return "No se pudo completar: verifica que el proveedor y el producto todavía existan.";
  if (error?.message?.toLowerCase().includes("already confirmed")) return "Este correo ya está activado. Inicia sesión o usa la recuperación de contraseña.";
  if (error?.message?.toLowerCase().includes("user already registered")) return "Ese correo ya tiene una cuenta. Inicia sesión o usa otro correo.";
  if (error?.message?.toLowerCase().includes("invalid login credentials")) return "Correo o contraseña incorrectos.";
  if (error?.code === "otp_expired"
    || (error?.message?.toLowerCase().includes("token")
      && (error.message.toLowerCase().includes("expired") || error.message.toLowerCase().includes("invalid")))) {
    return "El código no es válido o venció. Solicita uno nuevo.";
  }
  if (error?.message?.toLowerCase().includes("unsupported provider") || error?.message?.toLowerCase().includes("provider is not enabled")) return "Este proveedor aún no está configurado en Supabase. Consulta la guía del README.";
  if (error?.message?.includes("order_not_pending")) return "La orden ya no está pendiente y no se puede recibir.";
  if (error?.message?.includes("order_received")) return "Las órdenes recibidas no se pueden editar.";
  if (error?.message?.includes("order_not_editable")) return "Solo se pueden editar órdenes pendientes o canceladas.";
  if (error?.message?.includes("invalid_order_status")) return "El estado solicitado no es válido.";
  if (error?.message?.includes("order_has_no_items")) return "La orden no tiene productos para recibir.";
  return `${context}: ${error?.message || "Error desconocido."}`;
}

function fillSelect(select, items, placeholder, labelFor) {
  const selectedValue = select.value;
  const placeholderOption = new Option(placeholder, "");
  const options = items.map(item => new Option(labelFor(item), String(item.id)));
  select.replaceChildren(placeholderOption, ...options);
  if (items.some(item => String(item.id) === selectedValue)) select.value = selectedValue;
}

function selectedProductCost(select) {
  const product = data.products.find(item => String(item.id) === select.value);
  return product ? Number(product.unit_cost) : 0;
}

function updateOrderCalculation() {
  const form = $("#order-form");
  const quantity = Math.max(0, Number(form.elements.quantity.value) || 0);
  const subtotal = Math.round(selectedProductCost(form.elements.product_id) * quantity * 100) / 100;
  const tax = Math.round(subtotal * 18) / 100;
  $("#order-subtotal").textContent = money(subtotal);
  $("#order-tax").textContent = money(tax);
  $("#order-total").textContent = money(subtotal + tax);
}

function renderDashboard() {
  const total = data.orders.reduce((sum, order) => sum + Number(order.total || 0), 0);
  $("#stat-total").textContent = money(total);
  $("#stat-suppliers").textContent = String(data.suppliers.length);
  $("#stat-pending").textContent = String(data.orders.filter(order => order.status === "Pendiente").length);
  $("#stat-received").textContent = String(data.orders.filter(order => order.status === "Recibida").length);

  const rows = data.orders.slice(0, 6).map(order => {
    const row = document.createElement("tr");
    row.append(makeCell(order.code, "table-primary"));
    row.append(makeCell(order.supplier?.company || "Proveedor no disponible"));
    row.append(makeCell(money(order.itbis)));
    row.append(makeCell(money(order.total), "table-primary"));
    const status = document.createElement("td");
    const badge = document.createElement("span");
    badge.className = `status-badge status-${order.status}`;
    badge.textContent = order.status;
    status.append(badge);
    row.append(status);
    return row;
  });
  setRows($("#recent-orders"), rows, $("#recent-empty"));
}

function renderSuppliers() {
  $("#supplier-count").textContent = String(data.suppliers.length);
  const rows = data.suppliers.map(supplier => {
    const row = document.createElement("tr");
    row.append(makeCell(supplier.company, "table-primary"));
    row.append(makeCell(supplier.rnc));
    row.append(makeCell(supplier.contact));
    row.append(makeCell(supplier.phone));
    const actions = document.createElement("td");
    actions.append(makeAction("Editar", "edit-supplier", supplier.id));
    row.append(actions);
    return row;
  });
  setRows($("#supplier-rows"), rows, $("#supplier-empty"));
}

function renderProducts() {
  $("#product-count").textContent = String(data.products.length);
  const rows = data.products.map(product => {
    const row = document.createElement("tr");
    row.append(makeCell(product.code, "table-primary"));
    row.append(makeCell(product.name));
    row.append(makeCell(money(product.unit_cost)));
    row.append(makeCell(product.stock));
    const actions = document.createElement("td");
    actions.append(makeAction("Editar", "edit-product", product.id));
    row.append(actions);
    return row;
  });
  setRows($("#product-rows"), rows, $("#product-empty"));
}

function renderOrders() {
  $("#order-count").textContent = String(data.orders.length);
  const rows = data.orders.map(order => {
    const row = document.createElement("tr");
    row.append(makeCell(order.code, "table-primary"));
    row.append(makeCell(order.supplier?.company || "Proveedor no disponible"));
    row.append(makeCell(money(order.subtotal)));
    row.append(makeCell(money(order.itbis)));
    row.append(makeCell(money(order.total), "table-primary"));
    const statusCell = document.createElement("td");
    const badge = document.createElement("span");
    badge.className = `status-badge status-${order.status}`;
    badge.textContent = order.status;
    statusCell.append(badge);
    row.append(statusCell);
    const actionCell = document.createElement("td");
    if (order.status !== "Recibida") actionCell.append(makeAction("Editar", "edit-order", order.id));
    row.append(actionCell);
    return row;
  });
  setRows($("#order-rows"), rows, $("#order-empty"));
}

function renderReceiving() {
  const rows = data.orders.map(order => {
    const row = document.createElement("tr");
    row.append(makeCell(order.code, "table-primary"));
    row.append(makeCell(order.supplier?.company || "Proveedor no disponible"));
    row.append(makeCell(money(order.total)));
    const statusCell = document.createElement("td");
    const badge = document.createElement("span");
    badge.className = `status-badge status-${order.status}`;
    badge.textContent = order.status;
    statusCell.append(badge);
    row.append(statusCell);

    const actions = document.createElement("td");
    const actionRow = document.createElement("div");
    actionRow.className = "action-row";
    if (order.status === "Pendiente") {
      actionRow.append(makeAction("Recibir mercancía", "receive-order", order.id));
    }
    if (order.status !== "Recibida") {
      const stateSelect = document.createElement("select");
      stateSelect.className = "status-select";
      stateSelect.setAttribute("aria-label", `Cambiar estado de ${order.code}`);
      stateSelect.dataset.action = "change-order-status";
      stateSelect.dataset.id = String(order.id);
      stateSelect.add(new Option("Cambiar estado…", ""));
      stateSelect.add(new Option("Pendiente", "Pendiente"));
      stateSelect.add(new Option("Cancelada", "Cancelada"));
      actionRow.append(stateSelect);
    }
    actions.append(actionRow);
    row.append(actions);
    return row;
  });
  setRows($("#receiving-rows"), rows, $("#receiving-empty"));
}

function renderReports() {
  const total = data.orders.reduce((sum, order) => sum + Number(order.total || 0), 0);
  const rows = data.suppliers.map(supplier => {
    const supplierOrders = data.orders.filter(order => Number(order.supplier_id) === Number(supplier.id));
    const purchased = supplierOrders.reduce((sum, order) => sum + Number(order.total || 0), 0);
    const percent = total > 0 ? Math.round((purchased / total) * 100) : 0;
    const row = document.createElement("tr");
    row.append(makeCell(supplier.company, "table-primary"));
    row.append(makeCell(supplierOrders.length));
    row.append(makeCell(money(purchased)));
    const share = document.createElement("td");
    const track = document.createElement("div");
    track.className = "progress-track";
    track.setAttribute("aria-label", `${percent}% de participación`);
    const fill = document.createElement("div");
    fill.className = "progress-fill";
    fill.style.width = `${percent}%`;
    fill.textContent = `${percent}%`;
    track.append(fill);
    share.append(track);
    row.append(share);
    return row;
  });
  setRows($("#report-rows"), rows, $("#report-empty"));
}

function renderOrderOptions() {
  const supplierLabel = supplier => supplier.company;
  const productLabel = product => `${product.name} (${money(product.unit_cost)})`;
  fillSelect($("#order-form").elements.supplier_id, data.suppliers, "Selecciona un proveedor", supplierLabel);
  fillSelect($("#order-form").elements.product_id, data.products, "Selecciona un producto", productLabel);
  fillSelect($("#order-edit-form").elements.supplier_id, data.suppliers, "Selecciona un proveedor", supplierLabel);
  fillSelect($("#order-edit-form").elements.product_id, data.products, "Selecciona un producto", productLabel);
  updateOrderCalculation();
}

function renderAll() {
  renderDashboard();
  renderSuppliers();
  renderProducts();
  renderOrders();
  renderReceiving();
  renderReports();
  renderOrderOptions();
}

async function loadData() {
  const [suppliersResult, productsResult, ordersResult] = await Promise.all([
    supabase.from("suppliers").select("id, company, rnc, contact, phone").order("company"),
    supabase.from("products").select("id, code, name, unit_cost, stock").order("name"),
    supabase.from("orders")
      .select("id, code, supplier_id, subtotal, itbis, total, status, created_at, supplier:suppliers!orders_supplier_id_fkey(company), items:order_items!order_items_order_id_fkey(product_id, quantity, unit_cost, product:products!order_items_product_id_fkey(name, code))")
      .order("created_at", { ascending: false })
  ]);
  const failed = [suppliersResult, productsResult, ordersResult].find(result => result.error);
  if (failed?.error) throw failed.error;
  data = {
    suppliers: suppliersResult.data || [],
    products: productsResult.data || [],
    orders: ordersResult.data || []
  };
  renderAll();
}

async function enterApp(user) {
  if (activeUserId === user.id && !$("#app-screen").hidden) return;
  showLogin();
  setMessage($("#login-message"), "Verificando sesión...", "info");
  let allowed = false;
  try {
    const result = await supabase.rpc("is_app_user");
    if (result.error) throw result.error;
    allowed = result.data === true;
  } catch (error) {
    activeUserId = null;
    showLogin();
    setMessage($("#login-message"), explainError(error, "No se pudo verificar tu sesión"), "");
    return;
  }
  if (!allowed) {
    let signOutError = null;
    try {
      const result = await supabase.auth.signOut({ scope: "local" });
      signOutError = result.error;
    } catch (error) {
      signOutError = error;
    }
    activeUserId = null;
    showLogin();
    setMessage(
      $("#login-message"),
      signOutError
        ? `No se pudo cerrar la sesión: ${signOutError.message}`
        : "Supabase aún está bloqueando esta cuenta. Ejecuta supabase-public-access.sql en SQL Editor para habilitar las cuentas autenticadas.",
      ""
    );
    return;
  }
  activeUserId = user.id;
  setMessage($("#login-message"), "");
  showAuthenticated(user);
  showPage("dashboard");
  try {
    await loadData();
  } catch (error) {
    showAppMessage(explainError(error, "No se pudieron cargar los datos"), "error");
  }
}

function resetSupplierForm() {
  const form = $("#supplier-form");
  form.reset();
  editingSupplierId = null;
  $("#supplier-form-title").textContent = "Nuevo proveedor";
  form.querySelector('button[type="submit"]').textContent = "Guardar proveedor";
  $("#supplier-cancel").hidden = true;
}

function resetProductForm() {
  const form = $("#product-form");
  form.reset();
  editingProductId = null;
  $("#product-form-title").textContent = "Nuevo producto";
  form.querySelector('button[type="submit"]').textContent = "Guardar producto";
  $("#product-cancel").hidden = true;
}

function startSupplierEdit(id) {
  const supplier = data.suppliers.find(item => Number(item.id) === Number(id));
  if (!supplier) {
    showAppMessage("No se encontró el proveedor seleccionado. Actualiza la lista e inténtalo de nuevo.", "error");
    return;
  }
  const form = $("#supplier-form");
  form.elements.company.value = supplier.company;
  form.elements.rnc.value = supplier.rnc;
  form.elements.contact.value = supplier.contact || "";
  form.elements.phone.value = supplier.phone || "";
  editingSupplierId = supplier.id;
  $("#supplier-form-title").textContent = "Editar proveedor";
  form.querySelector('button[type="submit"]').textContent = "Guardar cambios";
  $("#supplier-cancel").hidden = false;
  form.elements.company.focus();
}

function startProductEdit(id) {
  const product = data.products.find(item => Number(item.id) === Number(id));
  if (!product) {
    showAppMessage("No se encontró el producto seleccionado. Actualiza la lista e inténtalo de nuevo.", "error");
    return;
  }
  const form = $("#product-form");
  form.elements.code.value = product.code;
  form.elements.name.value = product.name;
  form.elements.unit_cost.value = Number(product.unit_cost);
  form.elements.stock.value = Number(product.stock);
  editingProductId = product.id;
  $("#product-form-title").textContent = "Editar producto";
  form.querySelector('button[type="submit"]').textContent = "Guardar cambios";
  $("#product-cancel").hidden = false;
  form.elements.code.focus();
}

function openOrderEdit(id) {
  const order = data.orders.find(item => Number(item.id) === Number(id));
  if (!order) {
    showAppMessage("No se encontró la orden seleccionada. Actualiza la lista e inténtalo de nuevo.", "error");
    return;
  }
  if (order.status === "Recibida") {
    showAppMessage("Las órdenes recibidas no se pueden editar porque ya actualizaron el inventario.", "info");
    return;
  }
  const item = order.items?.[0];
  if (!item) {
    showAppMessage("La orden no tiene detalles de producto y no se puede editar.", "error");
    return;
  }
  const form = $("#order-edit-form");
  form.elements.id.value = String(order.id);
  form.elements.code.value = order.code;
  form.elements.supplier_id.value = String(order.supplier_id);
  form.elements.product_id.value = String(item.product_id || "");
  form.elements.quantity.value = String(item.quantity);
  if (!form.elements.product_id.value) {
    const product = data.products.find(entry => entry.code === item.product?.code);
    if (product) form.elements.product_id.value = String(product.id);
  }
  if (!form.elements.supplier_id.value || !form.elements.product_id.value) {
    showAppMessage("Falta el proveedor o producto original. Revisa el catálogo antes de editar.", "error");
    return;
  }
  $("#order-dialog").showModal();
}

async function runRpc(name, args, context) {
  const { error } = await supabase.rpc(name, args);
  if (error) throw new Error(explainError(error, context));
}

$("#login-form").addEventListener("submit", async event => {
  event.preventDefault();
  if (!supabase) {
    if (localPreviewAvailable) {
      const form = event.currentTarget;
      if (form.elements.email.value.trim() === localPreviewUser.username
        && form.elements.password.value === localPreviewUser.password) {
        await playLoginMusic();
        enterLocalPreview();
      } else {
        setMessage($("#login-message"), "Usuario o contraseña de prueba incorrectos. Usa admin / 1234.", "");
      }
      return;
    }
    setMessage($("#login-message"), "Falta configurar Supabase en supabase-config.js. Consulta README.md.", "info");
    return;
  }
  const form = event.currentTarget;
  const button = $("#login-submit");
  setMessage($("#login-message"), "");
  setBusy(button, true, "Verificando...");
  try {
    await playLoginMusic();
    const { error } = await supabase.auth.signInWithPassword({
      email: form.elements.email.value.trim(),
      password: form.elements.password.value
    });
    if (error) throw error;
    setMessage($("#login-message"), "Acceso correcto. Cargando el sistema…", "success");
  } catch (error) {
    setMessage($("#login-message"), explainError(error, "No se pudo iniciar sesión"), "");
  } finally {
    setBusy(button, false);
  }
});

$("#show-signup").addEventListener("click", () => {
  $("#signup-form").reset();
  setSignupPhase("credentials");
  setMessage(
    $("#signup-message"),
    supabase ? "" : "El registro de cuentas reales requiere configurar Supabase. Consulta README.md.",
    supabase ? "" : "info"
  );
  $("#signup-dialog").showModal();
});

$("#signup-close").addEventListener("click", () => $("#signup-dialog").close());
$("#signup-cancel").addEventListener("click", () => $("#signup-dialog").close());

function setSignupPhase(phase) {
  signupPhase = phase;
  const verifying = phase === "verification";
  $("#signup-fields").hidden = verifying;
  $("#signup-verification").hidden = !verifying;
  $("#signup-resend").hidden = !verifying;
  $("#signup-fields").querySelectorAll("input").forEach(input => { input.disabled = verifying; });
  $("#signup-verification").querySelectorAll("input").forEach(input => { input.disabled = !verifying; });
  $("#signup-submit").textContent = verifying ? "Confirmar correo" : "Crear cuenta";
}

function setRecoveryPhase(phase) {
  recoveryPhase = phase;
  const enteringCode = phase === "verification";
  const enteringPassword = phase !== "request";
  $("#recovery-code-fields").hidden = !enteringPassword;
  $("#recovery-code-field").hidden = phase === "verified";
  $("#recovery-resend").hidden = phase !== "verification";
  $("#recovery-code-field").querySelector("input").disabled = !enteringCode;
  $("#recovery-code-fields").querySelectorAll('input[name="password"], input[name="password_confirmation"]').forEach(input => {
    input.disabled = !enteringPassword;
  });
  $("#recovery-email").readOnly = enteringPassword;
  $("#recovery-submit").textContent = enteringPassword ? "Actualizar contraseña" : "Enviar código";
}

$("#signup-form").addEventListener("submit", async event => {
  event.preventDefault();
  if (!supabase) {
    setMessage($("#signup-message"), "No se puede registrar una cuenta real hasta configurar Supabase en supabase-config.js. Consulta README.md.", "info");
    return;
  }
  const form = event.currentTarget;
  const button = $("#signup-submit");
  const email = form.elements.email.value.trim();
  setMessage($("#signup-message"), "");
  setBusy(button, true, signupPhase === "credentials" ? "Creando cuenta..." : "Verificando código...");
  registrationInProgress = true;
  try {
    if (signupPhase === "credentials") {
      const password = form.elements.password.value;
      if (password !== form.elements.password_confirmation.value) {
        setMessage($("#signup-message"), "Las contraseñas no coinciden.", "");
        return;
      }
      const { data: signupData, error } = await supabase.auth.signUp({
        email,
        password,
        options: { emailRedirectTo: getAuthRedirectUrl() }
      });
      if (error) throw error;
      if (signupData.session) {
        if (signupData.user?.email_confirmed_at) {
          $("#signup-dialog").close();
          form.reset();
          setSignupPhase("credentials");
          await enterApp(signupData.user);
          return;
        }
        const { error: signOutError } = await supabase.auth.signOut({ scope: "local" });
        if (signOutError) throw signOutError;
        $("#signup-dialog").close();
        form.reset();
        setSignupPhase("credentials");
        setMessage(
          $("#login-message"),
          "La cuenta se creó sin pedir confirmación por código. Activa Confirm email en Supabase para exigir la verificación del correo.",
          "info"
        );
        return;
      }
      setSignupPhase("verification");
      setMessage($("#signup-message"), `Enviamos la confirmación a ${email}. Introduce el código si recibes uno, o abre el enlace del correo.`, "success");
      return;
    }
    const { data: verificationData, error } = await supabase.auth.verifyOtp({
      email,
      token: form.elements.signup_token.value.trim(),
      type: "signup"
    });
    if (error) throw error;
    if (!verificationData.user) throw new Error("La confirmación no devolvió la cuenta. Inicia sesión para continuar.");
    $("#signup-dialog").close();
    form.reset();
    setSignupPhase("credentials");
    await enterApp(verificationData.user);
  } catch (error) {
    setMessage($("#signup-message"), explainError(error, "No se pudo crear la cuenta"), "");
  } finally {
    registrationInProgress = false;
    setBusy(button, false);
  }
});

$("#signup-resend").addEventListener("click", async event => {
  const form = $("#signup-form");
  const emailInput = form.elements.email;
  if (!supabase || !emailInput.checkValidity()) {
    emailInput.reportValidity();
    return;
  }
  const email = emailInput.value.trim();
  const button = event.currentTarget;
  setMessage($("#signup-message"), "");
  setBusy(button, true, "Enviando...");
  try {
    const { error } = await supabase.auth.resend({
      type: "signup",
      email,
      options: { emailRedirectTo: getAuthRedirectUrl() }
    });
    if (error) throw error;
    form.elements.signup_token.value = "";
    setMessage($("#signup-message"), `Solicitamos un nuevo correo de confirmación para ${email}. Revisa también la carpeta de spam.`, "success");
  } catch (error) {
    setMessage($("#signup-message"), explainError(error, "No se pudo reenviar el código"), "");
  } finally {
    setBusy(button, false);
  }
});

function setActivationPhase(phase) {
  activationPhase = phase;
  const verifying = phase === "verification";
  $("#activation-code-fields").hidden = !verifying;
  $("#activation-email").readOnly = verifying;
  $("#activation-form").elements.activation_token.disabled = !verifying;
  $("#activation-submit").textContent = verifying ? "Confirmar correo" : "Enviar código";
}

$("#activate-email").addEventListener("click", () => {
  const form = $("#activation-form");
  form.reset();
  setActivationPhase("email");
  $("#activation-email").value = $("#login-email").value.trim();
  setMessage($("#activation-message"), "");
  $("#activation-dialog").showModal();
  $("#activation-email").focus();
});

function closeActivationDialog() {
  $("#activation-dialog").close();
  $("#activation-form").reset();
  setActivationPhase("email");
  setMessage($("#activation-message"), "");
}

$("#activation-close").addEventListener("click", closeActivationDialog);
$("#activation-cancel").addEventListener("click", closeActivationDialog);

$("#activation-form").addEventListener("submit", async event => {
  event.preventDefault();
  if (!supabase) {
    setMessage($("#activation-message"), "La activación por correo requiere configurar Supabase. Consulta README.md.", "info");
    return;
  }
  const form = event.currentTarget;
  const emailInput = $("#activation-email");
  if (!emailInput.checkValidity()) {
    emailInput.reportValidity();
    return;
  }
  const email = emailInput.value.trim();
  const button = $("#activation-submit");
  const resendButton = $("#activation-resend");
  setMessage($("#activation-message"), "");
  setBusy(button, true, activationPhase === "email" ? "Enviando código..." : "Verificando...");
  resendButton.disabled = true;
  registrationInProgress = true;
  try {
    if (activationPhase === "email") {
      const { error } = await supabase.auth.resend({
        type: "signup",
        email,
        options: { emailRedirectTo: getAuthRedirectUrl() }
      });
      if (error) throw error;
      setActivationPhase("verification");
      setMessage($("#activation-message"), `Si ${email} tiene una cuenta pendiente, enviamos un nuevo código. Revisa también la carpeta de spam.`, "success");
      return;
    }

    const { data: verificationData, error } = await supabase.auth.verifyOtp({
      email,
      token: form.elements.activation_token.value.trim(),
      type: "signup"
    });
    if (error) throw error;
    if (!verificationData.user) throw new Error("La confirmación no devolvió la cuenta. Inicia sesión para continuar.");
    closeActivationDialog();
    await enterApp(verificationData.user);
  } catch (error) {
    setMessage($("#activation-message"), explainError(error, activationPhase === "email" ? "No se pudo enviar el código" : "No se pudo activar la cuenta"), "");
  } finally {
    registrationInProgress = false;
    setBusy(button, false);
    resendButton.disabled = false;
  }
});

$("#activation-resend").addEventListener("click", async event => {
  if (!supabase) {
    setMessage($("#activation-message"), "La activación por correo requiere configurar Supabase. Consulta README.md.", "info");
    return;
  }
  const emailInput = $("#activation-email");
  if (!emailInput.checkValidity()) {
    emailInput.reportValidity();
    return;
  }
  const email = emailInput.value.trim();
  const button = event.currentTarget;
  setMessage($("#activation-message"), "");
  setBusy(button, true, "Enviando...");
  $("#activation-submit").disabled = true;
  try {
    const { error } = await supabase.auth.resend({
      type: "signup",
      email,
      options: { emailRedirectTo: getAuthRedirectUrl() }
    });
    if (error) throw error;
    $("#activation-form").elements.activation_token.value = "";
    setMessage($("#activation-message"), `Solicitamos un nuevo código para ${email}. Revisa también la carpeta de spam.`, "success");
  } catch (error) {
    setMessage($("#activation-message"), explainError(error, "No se pudo reenviar el código"), "");
  } finally {
    setBusy(button, false);
    $("#activation-submit").disabled = false;
  }
});

$("#show-recovery").addEventListener("click", () => {
  const form = $("#recovery-form");
  form.reset();
  $("#recovery-email").value = $("#login-email").value.trim();
  setRecoveryPhase("request");
  setMessage($("#recovery-message"), "");
  $("#recovery-dialog").showModal();
});

async function closeRecoveryDialog() {
  const recoveryLinkSession = recoveryPhase === "verified";
  $("#recovery-dialog").close();
  if (!recoveryLinkSession) return;
  try {
    const { error } = await supabase.auth.signOut({ scope: "local" });
    if (error) throw error;
    setMessage($("#login-message"), "Recuperación cancelada.", "info");
  } catch (error) {
    setMessage($("#login-message"), explainError(error, "No se pudo cerrar la sesión de recuperación"), "");
  } finally {
    registrationInProgress = false;
  }
}

$("#recovery-close").addEventListener("click", closeRecoveryDialog);
$("#recovery-cancel").addEventListener("click", closeRecoveryDialog);
$("#recovery-dialog").addEventListener("cancel", event => {
  if (recoveryPhase === "verified") {
    event.preventDefault();
    closeRecoveryDialog();
  }
});

$("#recovery-form").addEventListener("submit", async event => {
  event.preventDefault();
  if (!supabase) {
    setMessage($("#recovery-message"), "La recuperación requiere configurar Supabase. Consulta README.md.", "info");
    return;
  }
  const form = event.currentTarget;
  const button = $("#recovery-submit");
  const email = form.elements.email.value.trim();
  setMessage($("#recovery-message"), "");

  if (recoveryPhase !== "request"
    && form.elements.password.value !== form.elements.password_confirmation.value) {
    setMessage($("#recovery-message"), "Las contraseñas no coinciden.", "");
    return;
  }

  setBusy(button, true, recoveryPhase === "request" ? "Enviando código..." : "Actualizando...");
  registrationInProgress = true;
  try {
    if (recoveryPhase === "request") {
      const { error } = await supabase.auth.resetPasswordForEmail(email, {
        redirectTo: getAuthRedirectUrl()
      });
      if (error) throw error;
      setRecoveryPhase("verification");
      setMessage($("#recovery-message"), `Enviamos las instrucciones de recuperación a ${email}. Ingresa el código o abre el enlace que recibas.`, "success");
      return;
    }

    if (recoveryPhase === "verification") {
      const { error: verifyError } = await supabase.auth.verifyOtp({
        email,
        token: form.elements.recovery_token.value.trim(),
        type: "recovery"
      });
      if (verifyError) throw verifyError;
    }
    const { error: updateError } = await supabase.auth.updateUser({ password: form.elements.password.value });
    if (updateError) throw updateError;
    const { error: signOutError } = await supabase.auth.signOut({ scope: "local" });
    if (signOutError) {
      setMessage($("#recovery-message"), `La contraseña se actualizó, pero no se pudo cerrar la sesión: ${signOutError.message}`, "");
      return;
    }
    $("#recovery-dialog").close();
    form.reset();
    setRecoveryPhase("request");
    setMessage($("#login-message"), "Contraseña actualizada. Ya puedes iniciar sesión.", "success");
  } catch (error) {
    setMessage($("#recovery-message"), explainError(error, recoveryPhase === "request" ? "No se pudo enviar el código" : "No se pudo actualizar la contraseña"), "");
  } finally {
    registrationInProgress = false;
    setBusy(button, false);
  }
});

$("#recovery-resend").addEventListener("click", async event => {
  const emailInput = $("#recovery-email");
  if (!supabase || !emailInput.checkValidity()) {
    emailInput.reportValidity();
    return;
  }
  const email = emailInput.value.trim();
  const button = event.currentTarget;
  setMessage($("#recovery-message"), "");
  setBusy(button, true, "Enviando...");
  try {
    const { error } = await supabase.auth.resetPasswordForEmail(email, {
      redirectTo: getAuthRedirectUrl()
    });
    if (error) throw error;
    $("#recovery-form").elements.recovery_token.value = "";
    setMessage($("#recovery-message"), `Solicitamos un nuevo correo de recuperación para ${email}. Revisa también la carpeta de spam.`, "success");
  } catch (error) {
    setMessage($("#recovery-message"), explainError(error, "No se pudo reenviar el código"), "");
  } finally {
    setBusy(button, false);
  }
});

function getAuthRedirectUrl() {
  return `${window.location.origin}${window.location.pathname}`;
}

function updateProviderButtons(activeButton = null) {
  [$("#google-login"), $("#signup-google-login"), $("#add-google-account")].forEach(button => {
    const connecting = button === activeButton;
    button.disabled = Boolean(activeButton);
    button.setAttribute("aria-busy", String(connecting));
    button.querySelector(".provider-label").textContent = connecting ? "Conectando..." : button.dataset.label;
  });
}

function resetProviderLogin() {
  providerLoginInProgress = false;
  updateProviderButtons();
}

window.addEventListener("pageshow", resetProviderLogin);

async function signInWithProvider(provider, button) {
  const accountMenuLogin = button.id === "add-google-account";
  const message = accountMenuLogin
    ? null
    : button.closest("#signup-dialog")
      ? $("#signup-message")
      : $("#login-message");
  const setProviderMessage = (text, kind = "") => {
    if (!accountMenuLogin) {
      setMessage(message, text, kind);
      return;
    }
    if (text) {
      showAppMessage(text, kind === "info" ? "info" : "error");
    } else {
      $("#app-message").hidden = true;
      window.clearTimeout(messageTimer);
    }
  };
  if (!supabase) {
    setProviderMessage("El acceso con Google requiere configurar Supabase. Consulta README.md.", "info");
    return;
  }
  if (providerLoginInProgress) return;
  const providerName = "Google / Gmail";
  providerLoginInProgress = true;
  setProviderMessage("");
  updateProviderButtons(button);
  try {
    const { error } = await supabase.auth.signInWithOAuth({
      provider,
      options: {
        redirectTo: getAuthRedirectUrl(),
        queryParams: { prompt: "select_account" }
      }
    });
    if (error) throw error;
  } catch (error) {
    resetProviderLogin();
    const errorMessage = error?.message?.toLowerCase() || "";
    if (errorMessage.includes("unsupported provider") || errorMessage.includes("provider is not enabled")) {
      setProviderMessage(
        `${providerName} aún no está habilitado en Supabase. Actívalo en Authentication → Sign In / Providers y configura sus credenciales.`,
        "info"
      );
    } else {
      setProviderMessage(explainError(error, `No se pudo continuar con ${providerName}`));
    }
  }
}

$("#account-menu-toggle").addEventListener("click", () => {
  const menu = $("#account-menu");
  const opening = menu.hidden;
  menu.hidden = !opening;
  $("#account-menu-toggle").setAttribute("aria-expanded", String(opening));
  if (opening) $("#add-google-account").focus();
});
document.addEventListener("click", event => {
  if (!event.target.closest(".account-control")) closeAccountMenu();
});
document.addEventListener("keydown", event => {
  if (event.key === "Escape" && !$("#account-menu").hidden) closeAccountMenu(true);
});
$("#add-google-account").addEventListener("click", event => {
  closeAccountMenu();
  signInWithProvider("google", event.currentTarget);
});
$("#google-login").addEventListener("click", event => {
  signInWithProvider("google", event.currentTarget);
});
$("#signup-google-login").addEventListener("click", event => {
  signInWithProvider("google", event.currentTarget);
});
$("#activation-dialog").addEventListener("cancel", event => {
  event.preventDefault();
  closeActivationDialog();
});

if (!hasConfig) {
  if (localPreviewAvailable) {
    $("#login-email").type = "text";
    $("#login-email").value = localPreviewUser.username;
    $("#login-password").value = localPreviewUser.password;
    setMessage($("#login-message"), "Acceso de prueba local: admin / 1234. Solo muestra datos ficticios.", "info");
  } else {
    setMessage($("#login-message"), "Configura Supabase para iniciar sesión o crear una cuenta. Consulta README.md.", "info");
    $("#login-submit").disabled = true;
  }
} else {
  supabase = createClient(config.url, config.anonKey, {
    auth: { autoRefreshToken: true, persistSession: true, detectSessionInUrl: true }
  });
  supabase.auth.onAuthStateChange((event, session) => {
    if (session?.user && authCallbackType === "signup") {
      authCallbackType = null;
      registrationInProgress = true;
      if ($("#signup-dialog").open) $("#signup-dialog").close();
      window.setTimeout(() => {
        enterApp(session.user).catch(error => {
          showLogin();
          setMessage($("#login-message"), explainError(error, "No se pudo abrir la cuenta confirmada"), "");
        }).finally(() => {
          registrationInProgress = false;
        });
      }, 0);
      return;
    }
    if (session?.user && authCallbackType === "recovery") {
      authCallbackType = null;
      registrationInProgress = true;
      const form = $("#recovery-form");
      form.reset();
      $("#recovery-email").value = session.user.email || "";
      setRecoveryPhase("verified");
      setMessage($("#recovery-message"), "Enlace verificado. Escribe tu nueva contraseña.", "success");
      $("#recovery-dialog").showModal();
      return;
    }
    if (registrationInProgress && session?.user) return;
    window.setTimeout(() => {
      if (session?.user) {
        enterApp(session.user);
      } else {
        showLogin();
      }
    }, 0);
  });
  supabase.auth.getSession().then(({ data: sessionData, error }) => {
    if (error) {
      setMessage($("#login-message"), explainError(error, "No se pudo verificar la sesión"), "");
      return;
    }
    if (sessionData.session?.user && !registrationInProgress && !authCallbackType) enterApp(sessionData.session.user);
  }).catch(error => {
    setMessage($("#login-message"), explainError(error, "No se pudo verificar la sesión"), "");
  });
}

async function toggleMusic() {
  const audio = $("#login-audio");
  if (audio.paused) {
    await playLoginMusic();
  } else {
    audio.pause();
    updateMusicButton(false);
  }
}

$("#music-toggle").addEventListener("click", toggleMusic);
$("#app-music-toggle").addEventListener("click", toggleMusic);

$("#login-screen").addEventListener("pointerdown", event => {
  if (event.target.closest("#music-toggle, #music-volume, #login-submit, #show-signup, #activate-email")) return;
  playLoginMusic();
}, { once: true });

$("#login-screen").addEventListener("keydown", event => {
  if (event.target.closest("#music-toggle, #music-volume, #login-submit, #show-signup, #activate-email")) return;
  playLoginMusic();
}, { once: true });

$("#music-volume").addEventListener("input", event => {
  const volume = Number(event.currentTarget.value);
  $("#login-audio").volume = volume / 100;
  $("#music-volume-value").value = `${volume}%`;
  $("#music-volume-value").textContent = `${volume}%`;
  if (volume === 0) {
    $("#login-audio").pause();
    updateMusicButton(false);
  }
});

$("#login-audio").volume = Number($("#music-volume").value) / 100;

$$(".nav-link").forEach(button => button.addEventListener("click", () => showPage(button.dataset.page)));
$$("[data-go]").forEach(button => button.addEventListener("click", () => showPage(button.dataset.go)));

$("#supplier-form").addEventListener("submit", async event => {
  event.preventDefault();
  const form = event.currentTarget;
  const button = form.querySelector('button[type="submit"]');
  const payload = {
    company: form.elements.company.value.trim(),
    rnc: form.elements.rnc.value.trim(),
    contact: form.elements.contact.value.trim(),
    phone: form.elements.phone.value.trim()
  };
  setBusy(button, true);
  try {
    const wasEditing = Boolean(editingSupplierId);
    if (isDemoMode) {
      const duplicate = data.suppliers.some(item =>
        item.rnc.trim().toLowerCase() === payload.rnc.toLowerCase()
        && Number(item.id) !== Number(editingSupplierId)
      );
      if (duplicate) {
        showAppMessage("Ese RNC ya está registrado en los datos de prueba.", "error");
        return;
      }
      const nextData = copyDemoData(data);
      if (editingSupplierId) {
        const supplierId = Number(editingSupplierId);
        nextData.suppliers = nextData.suppliers.map(item =>
          Number(item.id) === supplierId ? { ...item, ...payload } : item
        );
        nextData.orders = nextData.orders.map(order =>
          Number(order.supplier_id) === supplierId
            ? { ...order, supplier: { company: payload.company } }
            : order
        );
      } else {
        nextData.suppliers.push({ id: nextDemoId(nextData.suppliers), ...payload });
      }
      if (commitDemoData(nextData, wasEditing ? "Proveedor actualizado." : "Proveedor registrado.")) resetSupplierForm();
      return;
    }
    const result = editingSupplierId
      ? await supabase.from("suppliers").update(payload).eq("id", editingSupplierId)
      : await supabase.from("suppliers").insert(payload);
    if (result.error) throw result.error;
    resetSupplierForm();
    await loadData();
    showAppMessage(wasEditing ? "Proveedor actualizado." : "Proveedor registrado.", "");
  } catch (error) {
    showAppMessage(explainError(error, "No se pudo guardar el proveedor"), "error");
  } finally {
    setBusy(button, false);
  }
});

$("#supplier-cancel").addEventListener("click", resetSupplierForm);

$("#product-form").addEventListener("submit", async event => {
  event.preventDefault();
  const form = event.currentTarget;
  const button = form.querySelector('button[type="submit"]');
  const payload = {
    code: form.elements.code.value.trim(),
    name: form.elements.name.value.trim(),
    unit_cost: Number(form.elements.unit_cost.value),
    stock: Number(form.elements.stock.value)
  };
  setBusy(button, true);
  try {
    const wasEditing = Boolean(editingProductId);
    if (isDemoMode) {
      const duplicate = data.products.some(item =>
        item.code.trim().toLowerCase() === payload.code.toLowerCase()
        && Number(item.id) !== Number(editingProductId)
      );
      if (duplicate) {
        showAppMessage("Ese código ya está registrado en los datos de prueba.", "error");
        return;
      }
      const nextData = copyDemoData(data);
      if (editingProductId) {
        const productId = Number(editingProductId);
        nextData.products = nextData.products.map(item =>
          Number(item.id) === productId ? { ...item, ...payload } : item
        );
        nextData.orders = nextData.orders.map(order => ({
          ...order,
          items: (order.items || []).map(item =>
            Number(item.product_id) === productId
              ? { ...item, product: { name: payload.name, code: payload.code } }
              : item
          )
        }));
      } else {
        nextData.products.push({ id: nextDemoId(nextData.products), ...payload });
      }
      if (commitDemoData(nextData, wasEditing ? "Producto actualizado." : "Producto registrado.")) resetProductForm();
      return;
    }
    const result = editingProductId
      ? await supabase.from("products").update(payload).eq("id", editingProductId)
      : await supabase.from("products").insert(payload);
    if (result.error) throw result.error;
    resetProductForm();
    await loadData();
    showAppMessage(wasEditing ? "Producto actualizado." : "Producto registrado.", "");
  } catch (error) {
    showAppMessage(explainError(error, "No se pudo guardar el producto"), "error");
  } finally {
    setBusy(button, false);
  }
});

$("#product-cancel").addEventListener("click", resetProductForm);

$("#order-form").addEventListener("submit", async event => {
  event.preventDefault();
  const form = event.currentTarget;
  const button = form.querySelector('button[type="submit"]');
  const payload = {
    p_code: form.elements.code.value.trim(),
    p_supplier_id: Number(form.elements.supplier_id.value),
    p_product_id: Number(form.elements.product_id.value),
    p_quantity: Number(form.elements.quantity.value)
  };
  setBusy(button, true, "Creando orden...");
  try {
    if (isDemoMode) {
      const code = payload.p_code;
      if (data.orders.some(order => order.code.trim().toLowerCase() === code.toLowerCase())) {
        showAppMessage("Ese código de orden ya existe en los datos de prueba.", "error");
        return;
      }
      const supplier = data.suppliers.find(item => Number(item.id) === payload.p_supplier_id);
      const product = data.products.find(item => Number(item.id) === payload.p_product_id);
      if (!supplier || !product) {
        showAppMessage("Selecciona un proveedor y un producto válidos.", "error");
        return;
      }
      const subtotal = Math.round(Number(product.unit_cost) * Number(payload.p_quantity) * 100) / 100;
      const itbis = Math.round(subtotal * 18) / 100;
      const total = Math.round((subtotal + itbis) * 100) / 100;
      const nextData = copyDemoData(data);
      nextData.orders.unshift({
        id: nextDemoId(nextData.orders),
        code,
        supplier_id: supplier.id,
        subtotal,
        itbis,
        total,
        status: "Pendiente",
        supplier: { company: supplier.company },
        items: [{
          product_id: product.id,
          quantity: Number(payload.p_quantity),
          unit_cost: Number(product.unit_cost),
          product: { name: product.name, code: product.code }
        }]
      });
      if (commitDemoData(nextData, "Orden creada en estado Pendiente.")) {
        form.reset();
        form.elements.quantity.value = "1";
        renderOrderOptions();
      }
      return;
    }
    await runRpc("create_purchase_order", payload, "No se pudo crear la orden");
    form.reset();
    form.elements.quantity.value = "1";
    renderOrderOptions();
    await loadData();
    showAppMessage("Orden creada en estado Pendiente.", "");
  } catch (error) {
    showAppMessage(error.message || explainError(error, "No se pudo crear la orden"), "error");
  } finally {
    setBusy(button, false);
  }
});

$("#order-form").elements.product_id.addEventListener("change", updateOrderCalculation);
$("#order-form").elements.quantity.addEventListener("input", updateOrderCalculation);

$("#order-rows").addEventListener("click", event => {
  const button = event.target.closest('[data-action="edit-order"]');
  if (button) openOrderEdit(button.dataset.id);
});

$("#order-edit-form").addEventListener("submit", async event => {
  event.preventDefault();
  const form = event.currentTarget;
  const button = form.querySelector('button[type="submit"]');
  setBusy(button, true, "Guardando...");
  try {
    if (isDemoMode) {
      const orderId = Number(form.elements.id.value);
      const order = data.orders.find(item => Number(item.id) === orderId);
      const code = form.elements.code.value.trim();
      if (!order || order.status === "Recibida") {
        showAppMessage("Esta orden no se puede editar.", "error");
        return;
      }
      if (data.orders.some(item => item.code.trim().toLowerCase() === code.toLowerCase() && Number(item.id) !== orderId)) {
        showAppMessage("Ese código de orden ya existe en los datos de prueba.", "error");
        return;
      }
      const supplierId = Number(form.elements.supplier_id.value);
      const productId = Number(form.elements.product_id.value);
      const supplier = data.suppliers.find(item => Number(item.id) === supplierId);
      const product = data.products.find(item => Number(item.id) === productId);
      const quantity = Number(form.elements.quantity.value);
      if (!supplier || !product || !Number.isInteger(quantity) || quantity < 1) {
        showAppMessage("Revisa el proveedor, producto y cantidad de la orden.", "error");
        return;
      }
      const subtotal = Math.round(Number(product.unit_cost) * quantity * 100) / 100;
      const itbis = Math.round(subtotal * 18) / 100;
      const total = Math.round((subtotal + itbis) * 100) / 100;
      const nextData = copyDemoData(data);
      nextData.orders = nextData.orders.map(item => Number(item.id) === orderId ? {
        ...item,
        code,
        supplier_id: supplier.id,
        subtotal,
        itbis,
        total,
        supplier: { company: supplier.company },
        items: [{
          product_id: product.id,
          quantity,
          unit_cost: Number(product.unit_cost),
          product: { name: product.name, code: product.code }
        }]
      } : item);
      if (commitDemoData(nextData, "Orden actualizada.")) $("#order-dialog").close();
      return;
    }
    await runRpc("update_purchase_order", {
      p_order_id: Number(form.elements.id.value),
      p_code: form.elements.code.value.trim(),
      p_supplier_id: Number(form.elements.supplier_id.value),
      p_product_id: Number(form.elements.product_id.value),
      p_quantity: Number(form.elements.quantity.value)
    }, "No se pudo actualizar la orden");
    $("#order-dialog").close();
    await loadData();
    showAppMessage("Orden actualizada.", "");
  } catch (error) {
    showAppMessage(error.message || explainError(error, "No se pudo actualizar la orden"), "error");
  } finally {
    setBusy(button, false);
  }
});

$("#order-dialog-close").addEventListener("click", () => $("#order-dialog").close());
$("#order-dialog-cancel").addEventListener("click", () => $("#order-dialog").close());
$("#order-dialog").addEventListener("click", event => {
  if (event.target === $("#order-dialog")) $("#order-dialog").close();
});

$("#supplier-rows").addEventListener("click", event => {
  const button = event.target.closest('[data-action="edit-supplier"]');
  if (button) startSupplierEdit(button.dataset.id);
});

$("#product-rows").addEventListener("click", event => {
  const button = event.target.closest('[data-action="edit-product"]');
  if (button) startProductEdit(button.dataset.id);
});

$("#receiving-rows").addEventListener("click", async event => {
  const button = event.target.closest('[data-action="receive-order"]');
  if (!button) return;
  if (isDemoMode) {
    const orderId = Number(button.dataset.id);
    const order = data.orders.find(item => Number(item.id) === orderId);
    const item = order?.items?.[0];
    const product = item && data.products.find(entry => Number(entry.id) === Number(item.product_id));
    if (!order || order.status !== "Pendiente" || !product) {
      showAppMessage("No se pudo recibir esta orden de prueba. Actualiza la lista e inténtalo de nuevo.", "error");
      return;
    }
    const nextData = copyDemoData(data);
    const nextOrder = nextData.orders.find(entry => Number(entry.id) === orderId);
    const nextProduct = nextData.products.find(entry => Number(entry.id) === Number(item.product_id));
    nextOrder.status = "Recibida";
    nextProduct.stock = Number(nextProduct.stock) + Number(item.quantity);
    commitDemoData(nextData, "Mercancía recibida y existencias actualizadas en esta vista local.");
    return;
  }
  button.disabled = true;
  const originalText = button.textContent;
  button.textContent = "Recibiendo...";
  try {
    await runRpc("receive_purchase_order", { p_order_id: Number(button.dataset.id) }, "No se pudo recibir la mercancía");
    await loadData();
    showAppMessage("Mercancía recibida y existencias actualizadas.", "");
  } catch (error) {
    showAppMessage(error.message || explainError(error, "No se pudo recibir la mercancía"), "error");
  } finally {
    button.disabled = false;
    button.textContent = originalText;
  }
});

$("#receiving-rows").addEventListener("change", async event => {
  const select = event.target.closest('[data-action="change-order-status"]');
  if (!select || !select.value) return;
  if (isDemoMode) {
    const orderId = Number(select.dataset.id);
    const order = data.orders.find(item => Number(item.id) === orderId);
    if (!order || order.status === "Recibida" || !["Pendiente", "Cancelada"].includes(select.value)) {
      showAppMessage("No se puede cambiar el estado de esta orden de prueba.", "error");
      return;
    }
    const nextData = copyDemoData(data);
    nextData.orders.find(item => Number(item.id) === orderId).status = select.value;
    commitDemoData(nextData, "Estado de la orden actualizado en esta vista local.");
    return;
  }
  select.disabled = true;
  try {
    await runRpc("set_purchase_order_status", {
      p_order_id: Number(select.dataset.id),
      p_new_status: select.value
    }, "No se pudo cambiar el estado");
    await loadData();
    showAppMessage("Estado de la orden actualizado.", "");
  } catch (error) {
    showAppMessage(error.message || explainError(error, "No se pudo cambiar el estado"), "error");
    await loadData();
  } finally {
    select.disabled = false;
  }
});

$("#logout-button").addEventListener("click", async () => {
  if (isDemoMode) {
    showLogin();
    return;
  }
  if (!supabase) return;
  closeAccountMenu();
  try {
    const { error } = await supabase.auth.signOut({ scope: "local" });
    if (error) showAppMessage(explainError(error, "No se pudo cerrar la sesión"), "error");
  } catch (error) {
    showAppMessage(explainError(error, "No se pudo cerrar la sesión"), "error");
  }
});

$("#demo-reset").addEventListener("click", () => {
  if (!isDemoMode) return;
  if (!commitDemoData(copyDemoData(demoData), "Datos de ejemplo restablecidos.")) return;
  resetSupplierForm();
  resetProductForm();
  if ($("#order-dialog").open) $("#order-dialog").close();
});
