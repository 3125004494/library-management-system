/* ============================================================
 * app.js —— 文献管理系统前端逻辑（严格以 C 桥接返回为准）
 * ============================================================ */
(function () {
  "use strict";

  const state = {
    view: "books",
    allBooks: [],
    books: [],
    summary: null,
    searchMode: "id",
    searchQuery: "",
    isFiltered: false,
    selectedBookId: null,
    selectedBook: null,
    activeTab: "borrow",
    btree: null,
    logsOrder: "desc",
    submitting: false,
  };

  /* -------------------- DOM 引用 -------------------- */
  const sidebar = document.querySelector(".sidebar");
  const navToggle = document.getElementById("navToggle");
  const navItems = Array.from(document.querySelectorAll(".nav-item"));
  const views = {
    books: document.getElementById("view-books"),
    btree: document.getElementById("view-btree"),
    logs: document.getElementById("view-logs"),
  };

  const sideOrder = document.getElementById("sideOrder");
  const sideTypes = document.getElementById("sideTypes");
  const sideCopies = document.getElementById("sideCopies");
  const sideReservations = document.getElementById("sideReservations");
  const reloadDiskBtn = document.getElementById("reloadDiskBtn");
  const externalNotice = document.getElementById("externalNotice");
  const bannerReloadBtn = document.getElementById("bannerReloadBtn");
  const globalToast = document.getElementById("globalToast");

  /* 首页检索与列表 */
  const searchForm = document.getElementById("searchForm");
  const searchMode = document.getElementById("searchMode");
  const searchInput = document.getElementById("searchInput");
  const searchSubmitBtn = document.getElementById("searchSubmitBtn");
  const resetSearchBtn = document.getElementById("resetSearchBtn");
  const openAddModalBtn = document.getElementById("openAddModalBtn");
  const listSummaryText = document.getElementById("listSummaryText");
  const searchErrorText = document.getElementById("searchErrorText");
  const booksTbody = document.getElementById("booksTbody");

  /* B 树页面 */
  const rebuildForm = document.getElementById("rebuildForm");
  const orderSelect = document.getElementById("orderSelect");
  const rebuildBtn = document.getElementById("rebuildBtn");
  const refreshBtreeBtn = document.getElementById("refreshBtreeBtn");
  const btOrder = document.getElementById("btOrder");
  const btKeyCount = document.getElementById("btKeyCount");
  const btNodeCount = document.getElementById("btNodeCount");
  const btDepth = document.getElementById("btDepth");
  const btValid = document.getElementById("btValid");
  const btreeMsgBanner = document.getElementById("btreeMsgBanner");
  const btRuleHint = document.getElementById("btRuleHint");
  const btreeCanvasWrap = document.getElementById("btreeCanvasWrap");
  const btSortedKeys = document.getElementById("btSortedKeys");
  const btIndented = document.getElementById("btIndented");

  /* 日志页面 */
  const logsPathDesc = document.getElementById("logsPathDesc");
  const logOrderSelect = document.getElementById("logOrderSelect");
  const refreshLogsBtn = document.getElementById("refreshLogsBtn");
  const logsFeedback = document.getElementById("logsFeedback");
  const logsTbody = document.getElementById("logsTbody");

  /* 详情抽屉 */
  const drawerBackdrop = document.getElementById("drawerBackdrop");
  const bookDrawer = document.getElementById("bookDrawer");
  const closeDrawerBtn = document.getElementById("closeDrawerBtn");
  const drawerBookId = document.getElementById("drawerBookId");
  const drawerTitle = document.getElementById("drawerTitle");
  const drawerAuthor = document.getElementById("drawerAuthor");
  const dTotal = document.getElementById("dTotal");
  const dStock = document.getElementById("dStock");
  const dBorrowed = document.getElementById("dBorrowed");
  const dResCount = document.getElementById("dResCount");
  const dEarliestText = document.getElementById("dEarliestText");
  const drawerActionBanner = document.getElementById("drawerActionBanner");
  const dLoansList = document.getElementById("dLoansList");
  const dResList = document.getElementById("dResList");

  const tabButtons = Array.from(document.querySelectorAll(".tab-btn"));
  const tabPanels = Array.from(document.querySelectorAll(".tab-panel"));

  const borrowForm = document.getElementById("borrowForm");
  const borrowBookId = document.getElementById("borrowBookId");
  const borrowCert = document.getElementById("borrowCert");
  const borrowDays = document.getElementById("borrowDays");
  const borrowCertErr = document.getElementById("borrowCertErr");
  const borrowDaysErr = document.getElementById("borrowDaysErr");
  const borrowSubmitBtn = document.getElementById("borrowSubmitBtn");

  const returnForm = document.getElementById("returnForm");
  const returnBookId = document.getElementById("returnBookId");
  const returnCert = document.getElementById("returnCert");
  const returnCertErr = document.getElementById("returnCertErr");
  const returnSubmitBtn = document.getElementById("returnSubmitBtn");

  const reserveForm = document.getElementById("reserveForm");
  const reserveBookId = document.getElementById("reserveBookId");
  const reserveCert = document.getElementById("reserveCert");
  const reserveCertErr = document.getElementById("reserveCertErr");
  const reserveSubmitBtn = document.getElementById("reserveSubmitBtn");

  const startRemoveBtn = document.getElementById("startRemoveBtn");
  const removeConfirmRow = document.getElementById("removeConfirmRow");
  const removeConfirmId = document.getElementById("removeConfirmId");
  const confirmRemoveBtn = document.getElementById("confirmRemoveBtn");
  const cancelRemoveBtn = document.getElementById("cancelRemoveBtn");

  /* 新购入库模态框 */
  const addModalBackdrop = document.getElementById("addModalBackdrop");
  const addModal = document.getElementById("addModal");
  const closeAddModalBtn = document.getElementById("closeAddModalBtn");
  const cancelAddModalBtn = document.getElementById("cancelAddModalBtn");
  const addBookForm = document.getElementById("addBookForm");
  const addExistingHint = document.getElementById("addExistingHint");
  const addErrorBanner = document.getElementById("addErrorBanner");
  const addId = document.getElementById("addId");
  const addName = document.getElementById("addName");
  const addAuthor = document.getElementById("addAuthor");
  const addQty = document.getElementById("addQty");
  const addNameReq = document.getElementById("addNameReq");
  const addAuthorReq = document.getElementById("addAuthorReq");
  const addIdErr = document.getElementById("addIdErr");
  const addNameErr = document.getElementById("addNameErr");
  const addAuthorErr = document.getElementById("addAuthorErr");
  const addQtyErr = document.getElementById("addQtyErr");
  const addSubmitBtn = document.getElementById("addSubmitBtn");

  /* -------------------- 工具函数 -------------------- */
  function escapeHtml(str) {
    return String(str == null ? "" : str)
      .replace(/&/g, "&amp;")
      .replace(/</g, "&lt;")
      .replace(/>/g, "&gt;")
      .replace(/"/g, "&quot;")
      .replace(/'/g, "&#39;");
  }

  function setBanner(el, type, text) {
    if (!text) {
      el.className = "banner hidden";
      el.textContent = "";
      return;
    }
    el.className = `banner banner-${type}`;
    el.textContent = text;
  }

  let toastTimer = null;
  function showToast(type, text) {
    if (toastTimer) clearTimeout(toastTimer);
    setBanner(globalToast, type, text);
    toastTimer = setTimeout(() => {
      setBanner(globalToast, "info", "");
    }, 5500);
  }

  function hasForbiddenSeparator(val) {
    return /[\t\r\n|]/.test(val);
  }

  async function apiRequest(url, options) {
    if (window.location.protocol === "file:") {
      throw new Error(
        "当前是通过双击 index.html（file://）直接打开的，无法连接 C 后端。请先运行启动脚本「启动网页端.bat」或执行 python web_server.py，再访问 http://127.0.0.1:8080/"
      );
    }
    let resp;
    try {
      resp = await fetch(url, {
        headers: { "Content-Type": "application/json" },
        ...options,
      });
    } catch (_) {
      throw new Error(
        "无法连接到本地服务（请确认已运行 python web_server.py 或双击「启动网页端.bat」，并访问 http://127.0.0.1:8080/）"
      );
    }
    let data = null;
    try {
      data = await resp.json();
    } catch (_) {
      throw new Error(`服务返回非 JSON 响应（HTTP ${resp.status}）`);
    }
    if (data && typeof data.externalChanged === "boolean") {
      externalNotice.classList.toggle("hidden", !data.externalChanged);
    }
    return { status: resp.status, data };
  }

  function updateSummary(summary) {
    if (!summary) return;
    state.summary = summary;
    sideOrder.textContent = `${summary.btreeOrder} 阶`;
    sideTypes.textContent = `${summary.bookTypes} / ${summary.maxBooks}`;
    sideCopies.textContent = `${summary.availableCopies} / ${summary.totalCopies}`;
    sideReservations.textContent = `${summary.reservationTotal} 人`;
    if (orderSelect && document.activeElement !== orderSelect) {
      orderSelect.value = String(summary.btreeOrder);
    }
  }

  /* -------------------- 导航切换 -------------------- */
  function switchView(viewName) {
    state.view = viewName;
    navItems.forEach((btn) => {
      const active = btn.dataset.view === viewName;
      btn.classList.toggle("active", active);
      if (active) btn.setAttribute("aria-current", "page");
      else btn.removeAttribute("aria-current");
    });
    Object.keys(views).forEach((key) => {
      views[key].classList.toggle("active", key === viewName);
    });
    sidebar.classList.remove("nav-open");
    navToggle.setAttribute("aria-expanded", "false");

    if (viewName === "btree") loadBTree();
    if (viewName === "logs") loadLogs();
  }

  navItems.forEach((btn) => {
    btn.addEventListener("click", () => switchView(btn.dataset.view));
  });

  navToggle.addEventListener("click", () => {
    const open = sidebar.classList.toggle("nav-open");
    navToggle.setAttribute("aria-expanded", open ? "true" : "false");
  });

  /* -------------------- 文献管理（首页） -------------------- */
  function bookStatusBadge(book) {
    if (book.stock > 0) {
      return `<span class="badge badge-ok">现存可借 (${book.stock})</span>`;
    }
    if (book.reservationCount > 0) {
      return `<span class="badge badge-warn">已借空 · ${book.reservationCount} 人预约</span>`;
    }
    return `<span class="badge badge-danger">已借空 (0)</span>`;
  }

  function renderBooksTable() {
    const list = state.books || [];
    if (state.isFiltered) {
      const label = state.searchMode === "id" ? `文献号 = ${state.searchQuery}` : `作者包含“${state.searchQuery}”`;
      listSummaryText.textContent = `当前筛选（${label}）：共 ${list.length} 种文献`;
    } else if (state.summary) {
      listSummaryText.textContent = `全部馆藏：共 ${list.length} 种，总馆藏 ${state.summary.totalCopies} 册，现存 ${state.summary.availableCopies} 册，在借 ${state.summary.borrowedCopies} 册`;
    } else {
      listSummaryText.textContent = `共 ${list.length} 种文献`;
    }

    resetSearchBtn.classList.toggle("hidden", !state.isFiltered);

    if (list.length === 0) {
      booksTbody.innerHTML = `<tr><td colspan="7" class="empty-cell">${
        state.isFiltered ? "未找到符合条件的文献，可点击「恢复完整列表」。" : "当前暂无馆藏文献，请点击「新购入库」添加。"
      }</td></tr>`;
      return;
    }

    booksTbody.innerHTML = list
      .map((book) => {
        const selected = state.selectedBookId === book.id ? "selected-row" : "";
        return `<tr class="clickable-row ${selected}" data-book-id="${book.id}" tabindex="0">
          <td class="mono">${book.id}</td>
          <td><strong>${escapeHtml(book.name)}</strong></td>
          <td>${escapeHtml(book.author)}</td>
          <td class="num">${book.total}</td>
          <td class="num"><strong>${book.stock}</strong></td>
          <td>${bookStatusBadge(book)}</td>
          <td>
            <button type="button" class="btn-link" data-action="open" data-book-id="${book.id}">详情 / 办理</button>
          </td>
        </tr>`;
      })
      .join("");
  }

  async function loadAllBooks() {
    try {
      const { data } = await apiRequest("/api/state");
      if (!data.ok) {
        showToast("error", data.message || "获取馆藏列表失败。");
        return;
      }
      state.allBooks = data.books || [];
      if (!state.isFiltered) {
        state.books = state.allBooks;
      }
      updateSummary(data.summary);
      if (!state.isFiltered) {
        renderBooksTable();
      }
    } catch (err) {
      booksTbody.innerHTML = `<tr><td colspan="7" class="empty-cell">读取数据失败：${escapeHtml(err.message)}</td></tr>`;
    }
  }

  async function runSearch(mode, query) {
    searchErrorText.textContent = "";
    searchInput.classList.remove("input-invalid");
    const q = query.trim();

    if (!q) {
      state.isFiltered = false;
      state.searchQuery = "";
      await loadAllBooks();
      return;
    }

    if (mode === "id") {
      if (!/^[1-9]\d*$/.test(q)) {
        searchErrorText.textContent = "按文献号查询时请输入正整数。";
        searchInput.classList.add("input-invalid");
        searchInput.focus();
        return;
      }
    } else if (hasForbiddenSeparator(q)) {
      searchErrorText.textContent = "查询关键字不能包含 | 或换行符。";
      searchInput.classList.add("input-invalid");
      searchInput.focus();
      return;
    }

    searchSubmitBtn.disabled = true;
    try {
      const url = `/api/books?mode=${encodeURIComponent(mode)}&q=${encodeURIComponent(q)}`;
      const { data } = await apiRequest(url);
      if (!data.ok) {
        searchErrorText.textContent = data.message || "查询失败。";
        return;
      }
      state.isFiltered = true;
      state.searchMode = mode;
      state.searchQuery = q;
      state.books = data.books || [];
      updateSummary(data.summary);
      renderBooksTable();
    } catch (err) {
      searchErrorText.textContent = `查询出错：${err.message}`;
    } finally {
      searchSubmitBtn.disabled = false;
    }
  }

  async function refreshCurrentList() {
    if (state.isFiltered) {
      // 同步更新全量缓存用于新购入库时识别已有文献号
      apiRequest("/api/state")
        .then(({ data }) => {
          if (data.ok) state.allBooks = data.books || [];
        })
        .catch(() => {});
      await runSearch(state.searchMode, state.searchQuery);
    } else {
      await loadAllBooks();
    }
  }

  searchMode.addEventListener("change", () => {
    searchErrorText.textContent = "";
    searchInput.classList.remove("input-invalid");
    searchInput.placeholder =
      searchMode.value === "id"
        ? "输入正整数文献号（如 103）"
        : "输入作者姓名或部分关键字（如 王）";
  });

  searchForm.addEventListener("submit", (e) => {
    e.preventDefault();
    runSearch(searchMode.value, searchInput.value);
  });

  resetSearchBtn.addEventListener("click", async () => {
    searchInput.value = "";
    searchErrorText.textContent = "";
    searchInput.classList.remove("input-invalid");
    state.isFiltered = false;
    state.searchQuery = "";
    await loadAllBooks();
  });

  booksTbody.addEventListener("click", (e) => {
    const tr = e.target.closest("tr[data-book-id]");
    if (!tr) return;
    openBookDrawer(Number(tr.dataset.bookId));
  });

  booksTbody.addEventListener("keydown", (e) => {
    if (e.key === "Enter" || e.key === " ") {
      const tr = e.target.closest("tr[data-book-id]");
      if (tr) {
        e.preventDefault();
        openBookDrawer(Number(tr.dataset.bookId));
      }
    }
  });

  /* -------------------- 详情抽屉与业务办理 -------------------- */
  function clearDrawerErrors() {
    [borrowCertErr, borrowDaysErr, returnCertErr, reserveCertErr].forEach((el) => {
      el.textContent = "";
    });
    [borrowCert, borrowDays, returnCert, reserveCert].forEach((el) => {
      el.classList.remove("input-invalid");
    });
  }

  function switchTab(tabName) {
    state.activeTab = tabName;
    tabButtons.forEach((btn) => {
      const active = btn.dataset.tab === tabName;
      btn.classList.toggle("active", active);
      btn.setAttribute("aria-selected", active ? "true" : "false");
    });
    tabPanels.forEach((panel) => {
      panel.classList.toggle("active", panel.dataset.panel === tabName);
    });
    removeConfirmRow.classList.add("hidden");
  }

  tabButtons.forEach((btn) => {
    btn.addEventListener("click", () => switchTab(btn.dataset.tab));
  });

  function renderDrawerDetail(book) {
    state.selectedBook = book;
    drawerBookId.textContent = `文献号 ${book.id}`;
    drawerTitle.textContent = book.name;
    drawerAuthor.textContent = `作者：${book.author}`;
    dTotal.textContent = book.total;
    dStock.textContent = book.stock;
    dBorrowed.textContent = book.borrowed;
    dResCount.textContent = book.reservationCount;

    borrowBookId.value = book.id;
    returnBookId.value = book.id;
    reserveBookId.value = book.id;
    removeConfirmId.textContent = String(book.id);

    if (book.earliestDue) {
      const overdueTag = book.earliestDue.overdue ? "（已逾期）" : "";
      dEarliestText.textContent = `${book.earliestDue.cert} · 应还 ${book.earliestDue.due}${overdueTag}`;
    } else {
      dEarliestText.textContent = "当前无在借记录";
    }

    if (!book.loans || book.loans.length === 0) {
      dLoansList.innerHTML = `<div class="detail-empty">暂无在借记录</div>`;
    } else {
      dLoansList.innerHTML = book.loans
        .map((item) => {
          const overdueHtml = item.overdue ? `<span class="badge badge-danger">逾期</span>` : "";
          return `<div class="detail-item">
            <div>
              <strong class="mono">${escapeHtml(item.cert)}</strong>
              <span class="meta-label"> · 应还 ${escapeHtml(item.due)}</span>
              ${overdueHtml}
            </div>
            <button type="button" class="btn btn-secondary btn-sm" data-quick-return="${escapeHtml(item.cert)}">填入归还</button>
          </div>`;
        })
        .join("");
    }

    if (!book.reservations || book.reservations.length === 0) {
      dResList.innerHTML = `<div class="detail-empty">暂无预约排队</div>`;
    } else {
      dResList.innerHTML = book.reservations
        .map((item) => {
          const headBadge = item.position === 1 ? `<span class="badge badge-info">队首 · 下次归还优先分配</span>` : "";
          return `<div class="detail-item">
            <div>
              <span class="mono">第 ${item.position} 位</span> ·
              <strong class="mono">${escapeHtml(item.cert)}</strong>
            </div>
            ${headBadge}
          </div>`;
        })
        .join("");
    }
  }

  async function openBookDrawer(bookId, keepBanner) {
    state.selectedBookId = bookId;
    renderBooksTable();
    if (!keepBanner) {
      setBanner(drawerActionBanner, "info", "");
    }
    clearDrawerErrors();
    removeConfirmRow.classList.add("hidden");

    const cached = state.allBooks.find((b) => b.id === bookId);
    drawerBookId.textContent = `文献号 ${bookId}`;
    drawerTitle.textContent = cached ? cached.name : "正在加载…";
    drawerAuthor.textContent = cached ? `作者：${cached.author}` : "正在读取最新状态…";
    dLoansList.innerHTML = `<div class="detail-empty">正在读取借阅记录…</div>`;
    dResList.innerHTML = `<div class="detail-empty">正在读取预约队列…</div>`;

    drawerBackdrop.classList.remove("hidden");
    bookDrawer.classList.remove("hidden");

    try {
      const { data } = await apiRequest(`/api/books/${encodeURIComponent(bookId)}`);
      if (state.selectedBookId !== bookId) return;
      if (!data.ok || !data.book) {
        setBanner(drawerActionBanner, "error", data.message || "未找到该文献详情。");
        return;
      }
      renderDrawerDetail(data.book);
    } catch (err) {
      if (state.selectedBookId !== bookId) return;
      setBanner(drawerActionBanner, "error", `加载文献详情失败：${err.message}`);
    }
  }

  function closeBookDrawer() {
    state.selectedBookId = null;
    state.selectedBook = null;
    drawerBackdrop.classList.add("hidden");
    bookDrawer.classList.add("hidden");
    renderBooksTable();
  }

  closeDrawerBtn.addEventListener("click", closeBookDrawer);
  drawerBackdrop.addEventListener("click", closeBookDrawer);

  dLoansList.addEventListener("click", (e) => {
    const btn = e.target.closest("[data-quick-return]");
    if (!btn) return;
    returnCert.value = btn.dataset.quickReturn;
    returnCertErr.textContent = "";
    returnCert.classList.remove("input-invalid");
    switchTab("return");
    returnCert.focus();
  });

  function setDrawerBusy(busy) {
    state.submitting = busy;
    borrowSubmitBtn.disabled = busy;
    returnSubmitBtn.disabled = busy;
    reserveSubmitBtn.disabled = busy;
    startRemoveBtn.disabled = busy;
    confirmRemoveBtn.disabled = busy;
  }

  /* 借阅提交 */
  borrowForm.addEventListener("submit", async (e) => {
    e.preventDefault();
    if (state.submitting) return;
    clearDrawerErrors();
    setBanner(drawerActionBanner, "info", "");

    const id = borrowBookId.value;
    const cert = borrowCert.value.trim();
    const daysRaw = borrowDays.value.trim();

    let invalid = false;
    if (!cert) {
      borrowCertErr.textContent = "请输入借阅者证件号。";
      borrowCert.classList.add("input-invalid");
      invalid = true;
    } else if (hasForbiddenSeparator(cert)) {
      borrowCertErr.textContent = "证件号不能包含 |、制表符或换行符。";
      borrowCert.classList.add("input-invalid");
      invalid = true;
    }

    if (daysRaw !== "" && !/^[1-9]\d*$/.test(daysRaw)) {
      borrowDaysErr.textContent = "借期必须为正整数天（默认 30 天）。";
      borrowDays.classList.add("input-invalid");
      invalid = true;
    }
    if (invalid) return;

    setDrawerBusy(true);
    try {
      const { data } = await apiRequest(`/api/books/${encodeURIComponent(id)}/borrow`, {
        method: "POST",
        body: JSON.stringify({ cert, days: daysRaw || "30" }),
      });
      if (data.summary) updateSummary(data.summary);
      if (!data.ok) {
        setBanner(drawerActionBanner, "error", data.message || "借阅失败。");
        if (data.message && data.message.includes("证件")) {
          borrowCertErr.textContent = data.message;
          borrowCert.classList.add("input-invalid");
        }
        return;
      }
      setBanner(drawerActionBanner, "ok", data.message);
      borrowCert.value = "";
      if (data.book) renderDrawerDetail(data.book);
      await refreshCurrentList();
    } catch (err) {
      setBanner(drawerActionBanner, "error", `借阅请求失败：${err.message}`);
    } finally {
      setDrawerBusy(false);
    }
  });

  /* 归还提交 */
  returnForm.addEventListener("submit", async (e) => {
    e.preventDefault();
    if (state.submitting) return;
    clearDrawerErrors();
    setBanner(drawerActionBanner, "info", "");

    const id = returnBookId.value;
    const cert = returnCert.value.trim();
    if (!cert) {
      returnCertErr.textContent = "请输入归还者证件号。";
      returnCert.classList.add("input-invalid");
      return;
    }
    if (hasForbiddenSeparator(cert)) {
      returnCertErr.textContent = "证件号不能包含 |、制表符或换行符。";
      returnCert.classList.add("input-invalid");
      return;
    }

    setDrawerBusy(true);
    try {
      const { data } = await apiRequest(`/api/books/${encodeURIComponent(id)}/return`, {
        method: "POST",
        body: JSON.stringify({ cert }),
      });
      if (data.summary) updateSummary(data.summary);
      if (!data.ok) {
        setBanner(drawerActionBanner, "error", data.message || "归还失败。");
        returnCertErr.textContent = data.message || "归还失败。";
        returnCert.classList.add("input-invalid");
        return;
      }
      const bannerType = data.assignedToReservation ? "info" : "ok";
      setBanner(drawerActionBanner, bannerType, data.message);
      returnCert.value = "";
      if (data.book) renderDrawerDetail(data.book);
      await refreshCurrentList();
    } catch (err) {
      setBanner(drawerActionBanner, "error", `归还请求失败：${err.message}`);
    } finally {
      setDrawerBusy(false);
    }
  });

  /* 预约提交 */
  reserveForm.addEventListener("submit", async (e) => {
    e.preventDefault();
    if (state.submitting) return;
    clearDrawerErrors();
    setBanner(drawerActionBanner, "info", "");

    const id = reserveBookId.value;
    const cert = reserveCert.value.trim();
    if (!cert) {
      reserveCertErr.textContent = "请输入预约者证件号。";
      reserveCert.classList.add("input-invalid");
      return;
    }
    if (hasForbiddenSeparator(cert)) {
      reserveCertErr.textContent = "证件号不能包含 |、制表符或换行符。";
      reserveCert.classList.add("input-invalid");
      return;
    }

    setDrawerBusy(true);
    try {
      const { data } = await apiRequest(`/api/books/${encodeURIComponent(id)}/reserve`, {
        method: "POST",
        body: JSON.stringify({ cert }),
      });
      if (data.summary) updateSummary(data.summary);
      if (!data.ok) {
        setBanner(drawerActionBanner, "error", data.message || "预约失败。");
        reserveCertErr.textContent = data.message || "预约失败。";
        reserveCert.classList.add("input-invalid");
        return;
      }
      setBanner(drawerActionBanner, "ok", data.message);
      reserveCert.value = "";
      if (data.book) renderDrawerDetail(data.book);
      await refreshCurrentList();
    } catch (err) {
      setBanner(drawerActionBanner, "error", `预约请求失败：${err.message}`);
    } finally {
      setDrawerBusy(false);
    }
  });

  /* 清除文献 */
  startRemoveBtn.addEventListener("click", () => {
    setBanner(drawerActionBanner, "info", "");
    removeConfirmRow.classList.remove("hidden");
  });

  cancelRemoveBtn.addEventListener("click", () => {
    removeConfirmRow.classList.add("hidden");
  });

  confirmRemoveBtn.addEventListener("click", async () => {
    if (state.submitting || !state.selectedBookId) return;
    setDrawerBusy(true);
    setBanner(drawerActionBanner, "info", "");
    try {
      const { data } = await apiRequest(`/api/books/${encodeURIComponent(state.selectedBookId)}`, {
        method: "DELETE",
      });
      if (data.summary) updateSummary(data.summary);
      if (!data.ok) {
        removeConfirmRow.classList.add("hidden");
        setBanner(drawerActionBanner, "error", data.message || "清除失败。");
        return;
      }
      closeBookDrawer();
      showToast("ok", data.message || "清除成功。");
      await refreshCurrentList();
    } catch (err) {
      setBanner(drawerActionBanner, "error", `清除请求失败：${err.message}`);
    } finally {
      setDrawerBusy(false);
    }
  });

  /* -------------------- 新购入库模态框 -------------------- */
  function clearAddErrors() {
    [addIdErr, addNameErr, addAuthorErr, addQtyErr].forEach((el) => {
      el.textContent = "";
    });
    [addId, addName, addAuthor, addQty].forEach((el) => {
      el.classList.remove("input-invalid");
    });
    setBanner(addErrorBanner, "error", "");
  }

  function inspectExistingBookId() {
    const raw = addId.value.trim();
    if (!/^[1-9]\d*$/.test(raw)) {
      setBanner(addExistingHint, "info", "");
      addNameReq.classList.remove("hidden");
      addAuthorReq.classList.remove("hidden");
      addName.disabled = false;
      addAuthor.disabled = false;
      addSubmitBtn.textContent = "确认入库";
      return null;
    }
    const idNum = Number(raw);
    const existing = state.allBooks.find((b) => b.id === idNum) || null;
    if (existing) {
      setBanner(
        addExistingHint,
        "info",
        `文献号 ${existing.id}《${existing.name}》（作者：${existing.author}）已在库中，当前总库存 ${existing.total}、现存 ${existing.stock}。本次提交将按 C 端规则增加库存，不会修改原文献名与作者。`
      );
      addName.value = existing.name;
      addAuthor.value = existing.author;
      addName.disabled = true;
      addAuthor.disabled = true;
      addNameReq.classList.add("hidden");
      addAuthorReq.classList.add("hidden");
      addSubmitBtn.textContent = "确认增加库存";
    } else {
      setBanner(addExistingHint, "info", "");
      if (addName.disabled) {
        addName.value = "";
        addAuthor.value = "";
      }
      addName.disabled = false;
      addAuthor.disabled = false;
      addNameReq.classList.remove("hidden");
      addAuthorReq.classList.remove("hidden");
      addSubmitBtn.textContent = "确认入库";
    }
    return existing;
  }

  function openAddModal() {
    clearAddErrors();
    addId.value = "";
    addName.value = "";
    addAuthor.value = "";
    addQty.value = "1";
    inspectExistingBookId();
    addModalBackdrop.classList.remove("hidden");
    addModal.classList.remove("hidden");
    addId.focus();
  }

  function closeAddModal() {
    addModalBackdrop.classList.add("hidden");
    addModal.classList.add("hidden");
  }

  openAddModalBtn.addEventListener("click", openAddModal);
  closeAddModalBtn.addEventListener("click", closeAddModal);
  cancelAddModalBtn.addEventListener("click", closeAddModal);
  addModalBackdrop.addEventListener("click", closeAddModal);
  addId.addEventListener("input", inspectExistingBookId);

  addBookForm.addEventListener("submit", async (e) => {
    e.preventDefault();
    if (state.submitting) return;
    clearAddErrors();

    const idStr = addId.value.trim();
    const existing = inspectExistingBookId();
    const name = addName.value.trim();
    const author = addAuthor.value.trim();
    const qtyStr = addQty.value.trim();

    let invalid = false;
    if (!/^[1-9]\d*$/.test(idStr)) {
      addIdErr.textContent = "文献号必须为正整数。";
      addId.classList.add("input-invalid");
      invalid = true;
    }
    if (!existing) {
      if (!name) {
        addNameErr.textContent = "请输入文献名。";
        addName.classList.add("input-invalid");
        invalid = true;
      } else if (hasForbiddenSeparator(name)) {
        addNameErr.textContent = "文献名不能包含 |、制表符或换行符。";
        addName.classList.add("input-invalid");
        invalid = true;
      }
      if (!author) {
        addAuthorErr.textContent = "请输入作者。";
        addAuthor.classList.add("input-invalid");
        invalid = true;
      } else if (hasForbiddenSeparator(author)) {
        addAuthorErr.textContent = "作者不能包含 |、制表符或换行符。";
        addAuthor.classList.add("input-invalid");
        invalid = true;
      }
    }
    if (!/^[1-9]\d*$/.test(qtyStr)) {
      addQtyErr.textContent = "入库数量必须为大于 0 的整数。";
      addQty.classList.add("input-invalid");
      invalid = true;
    }
    if (invalid) return;

    state.submitting = true;
    addSubmitBtn.disabled = true;
    try {
      const { data } = await apiRequest("/api/books", {
        method: "POST",
        body: JSON.stringify({ id: idStr, name, author, qty: qtyStr }),
      });
      if (data.summary) updateSummary(data.summary);
      if (!data.ok) {
        setBanner(addErrorBanner, "error", data.message || "入库失败。");
        return;
      }
      closeAddModal();
      showToast("ok", data.message || "入库成功。");
      await refreshCurrentList();
      if (state.selectedBookId && data.book && data.book.id === state.selectedBookId) {
        renderDrawerDetail(data.book);
      }
    } catch (err) {
      setBanner(addErrorBanner, "error", `入库请求失败：${err.message}`);
    } finally {
      state.submitting = false;
      addSubmitBtn.disabled = false;
    }
  });

  /* -------------------- B 树索引页面 -------------------- */
  function renderBTreeSvg(btree) {
    if (!btree || !btree.root) {
      btreeCanvasWrap.innerHTML = `<div class="empty-cell">当前 B 树为空（尚无文献关键字）。</div>`;
      return;
    }

    const KEY_W = 46;
    const NODE_PAD_X = 8;
    const NODE_H = 34;
    const LEVEL_GAP = 72;
    const SIBLING_GAP = 16;
    const MARGIN = 20;

    function nodeWidth(node) {
      return Math.max(52, node.keys.length * KEY_W + NODE_PAD_X * 2);
    }

    function measure(node) {
      const selfW = nodeWidth(node);
      if (!node.children || node.children.length === 0) {
        node._selfW = selfW;
        node._subW = selfW;
        return selfW;
      }
      let childrenW = 0;
      node.children.forEach((c, idx) => {
        childrenW += measure(c);
        if (idx > 0) childrenW += SIBLING_GAP;
      });
      node._selfW = selfW;
      node._subW = Math.max(selfW, childrenW);
      return node._subW;
    }

    function layout(node, leftX, depth) {
      node._x = leftX + node._subW / 2;
      node._y = MARGIN + depth * LEVEL_GAP;
      if (!node.children || node.children.length === 0) return;
      let childrenTotal = 0;
      node.children.forEach((c, idx) => {
        childrenTotal += c._subW;
        if (idx > 0) childrenTotal += SIBLING_GAP;
      });
      let cursor = node._x - childrenTotal / 2;
      node.children.forEach((c) => {
        layout(c, cursor, depth + 1);
        cursor += c._subW + SIBLING_GAP;
      });
    }

    const totalW = measure(btree.root) + MARGIN * 2;
    const totalH = Math.max(160, btree.depth * LEVEL_GAP + MARGIN * 2);
    layout(btree.root, MARGIN, 0);

    const edges = [];
    const nodes = [];

    function collectSvg(node, isRoot) {
      const boxLeft = node._x - node._selfW / 2;
      if (node.children && node.children.length > 0) {
        node.children.forEach((child, idx) => {
          const anchorX = boxLeft + NODE_PAD_X + idx * KEY_W;
          const startY = node._y + NODE_H;
          const endX = child._x;
          const endY = child._y;
          const midY = (startY + endY) / 2;
          edges.push(
            `<path class="btree-edge" d="M ${anchorX} ${startY} C ${anchorX} ${midY}, ${endX} ${midY}, ${endX} ${endY}" />`
          );
          collectSvg(child, false);
        });
      }

      const cls = isRoot ? "btree-node-box btree-node-root" : "btree-node-box";
      let inner = `<rect class="${cls}" x="${boxLeft}" y="${node._y}" width="${node._selfW}" height="${NODE_H}" rx="5" />`;
      node.keys.forEach((k, idx) => {
        const kx = boxLeft + NODE_PAD_X + idx * KEY_W;
        if (idx > 0) {
          inner += `<line class="btree-key-sep" x1="${kx}" y1="${node._y + 4}" x2="${kx}" y2="${node._y + NODE_H - 4}" />`;
        }
        inner += `<g class="btree-key-btn" data-btree-key="${k}" role="button" tabindex="0" aria-label="查看文献号 ${k}">
          <rect class="btree-key-cell" x="${kx}" y="${node._y + 2}" width="${KEY_W}" height="${NODE_H - 4}" rx="3" />
          <text class="btree-key-text" x="${kx + KEY_W / 2}" y="${node._y + NODE_H / 2}">${k}</text>
        </g>`;
      });
      nodes.push(`<g>${inner}</g>`);
    }

    collectSvg(btree.root, true);

    btreeCanvasWrap.innerHTML = `<svg class="btree-svg" width="${totalW}" height="${totalH}" viewBox="0 0 ${totalW} ${totalH}" role="img" aria-label="${btree.order} 阶 B 树结构图">
      ${edges.join("")}
      ${nodes.join("")}
    </svg>`;
  }

  function renderBTreePage(btree) {
    state.btree = btree;
    btOrder.textContent = `${btree.order} 阶`;
    btKeyCount.textContent = String(btree.keyCount);
    btNodeCount.textContent = String(btree.nodeCount);
    btDepth.textContent = String(btree.depth);
    btValid.textContent = btree.valid ? "通过" : "失败";
    btValid.className = `metric-value ${btree.valid ? "valid-ok" : "valid-fail"}`;
    btRuleHint.textContent = `非根节点关键字数范围：${btree.minKey} ~ ${btree.maxKey}（阶数 m=${btree.order}）`;
    btSortedKeys.textContent = btree.keys && btree.keys.length ? btree.keys.join("  ") : "(空)";
    btIndented.textContent = (btree.indented || "(空树)").trimEnd();
    orderSelect.value = String(btree.order);
    renderBTreeSvg(btree);
  }

  async function loadBTree() {
    try {
      const { data } = await apiRequest("/api/btree");
      if (!data.ok || !data.btree) {
        setBanner(btreeMsgBanner, "error", data.message || "读取 B 树索引失败。");
        return;
      }
      renderBTreePage(data.btree);
    } catch (err) {
      setBanner(btreeMsgBanner, "error", `读取 B 树索引失败：${err.message}`);
    }
  }

  rebuildForm.addEventListener("submit", async (e) => {
    e.preventDefault();
    if (state.submitting) return;
    setBanner(btreeMsgBanner, "info", "");
    state.submitting = true;
    rebuildBtn.disabled = true;
    try {
      const { data } = await apiRequest("/api/btree/rebuild", {
        method: "POST",
        body: JSON.stringify({ order: orderSelect.value }),
      });
      if (data.summary) updateSummary(data.summary);
      if (!data.ok) {
        setBanner(btreeMsgBanner, "error", data.message || "重建索引失败。");
        return;
      }
      setBanner(btreeMsgBanner, "ok", data.message || "重建索引成功。");
      if (data.btree) renderBTreePage(data.btree);
    } catch (err) {
      setBanner(btreeMsgBanner, "error", `重建索引失败：${err.message}`);
    } finally {
      state.submitting = false;
      rebuildBtn.disabled = false;
    }
  });

  refreshBtreeBtn.addEventListener("click", () => {
    setBanner(btreeMsgBanner, "info", "");
    loadBTree();
  });

  btreeCanvasWrap.addEventListener("click", (e) => {
    const keyNode = e.target.closest("[data-btree-key]");
    if (!keyNode) return;
    openBookDrawer(Number(keyNode.dataset.btreeKey));
  });

  btreeCanvasWrap.addEventListener("keydown", (e) => {
    if (e.key === "Enter" || e.key === " ") {
      const keyNode = e.target.closest("[data-btree-key]");
      if (keyNode) {
        e.preventDefault();
        openBookDrawer(Number(keyNode.dataset.btreeKey));
      }
    }
  });

  /* -------------------- 操作日志页面 -------------------- */
  async function loadLogs() {
    setBanner(logsFeedback, "info", "");
    try {
      const { data } = await apiRequest(`/api/logs?order=${encodeURIComponent(state.logsOrder)}`);
      logsPathDesc.textContent = data.path ? `当前日志文件：${data.path}` : "读取真实日志文件 log.txt";
      if (!data.ok) {
        setBanner(logsFeedback, "error", data.message || "读取日志失败。");
        logsTbody.innerHTML = `<tr><td colspan="4" class="empty-cell">日志文件读取失败，请检查文件权限或编码。</td></tr>`;
        return;
      }
      const entries = data.entries || [];
      if (entries.length === 0) {
        logsTbody.innerHTML = `<tr><td colspan="4" class="empty-cell">${escapeHtml(
          data.message || "暂无操作日志记录。"
        )}</td></tr>`;
        return;
      }
      logsTbody.innerHTML = entries
        .map((item) => {
          return `<tr>
            <td class="mono">${item.line}</td>
            <td class="mono">${escapeHtml(item.time || "-")}</td>
            <td><span class="badge badge-info">${escapeHtml(item.action)}</span></td>
            <td>${escapeHtml(item.detail)}</td>
          </tr>`;
        })
        .join("");
    } catch (err) {
      setBanner(logsFeedback, "error", `读取日志请求失败：${err.message}`);
      logsTbody.innerHTML = `<tr><td colspan="4" class="empty-cell">无法连接到本地服务，日志读取失败。</td></tr>`;
    }
  }

  logOrderSelect.addEventListener("change", () => {
    state.logsOrder = logOrderSelect.value;
    loadLogs();
  });

  refreshLogsBtn.addEventListener("click", loadLogs);

  /* -------------------- 磁盘重载与全局快捷键 -------------------- */
  async function reloadFromDisk() {
    try {
      const { data } = await apiRequest("/api/reload", { method: "POST", body: "{}" });
      if (!data.ok) {
        showToast("error", data.message || "重载失败。");
        return;
      }
      updateSummary(data.summary);
      state.allBooks = data.books || [];
      if (state.isFiltered) {
        await runSearch(state.searchMode, state.searchQuery);
      } else {
        state.books = state.allBooks;
        renderBooksTable();
      }
      if (state.view === "btree") await loadBTree();
      if (state.selectedBookId) {
        const exists = state.allBooks.some((b) => b.id === state.selectedBookId);
        if (exists) await openBookDrawer(state.selectedBookId, true);
        else closeBookDrawer();
      }
      showToast("info", data.message);
    } catch (err) {
      showToast("error", `从磁盘重新加载失败：${err.message}`);
    }
  }

  reloadDiskBtn.addEventListener("click", reloadFromDisk);
  bannerReloadBtn.addEventListener("click", reloadFromDisk);

  document.addEventListener("keydown", (e) => {
    if (e.key === "Escape") {
      if (!addModal.classList.contains("hidden")) {
        closeAddModal();
      } else if (!bookDrawer.classList.contains("hidden")) {
        closeBookDrawer();
      }
    }
  });

  /* -------------------- 初始化 -------------------- */
  loadAllBooks();
})();
