(function () {
  const COMP_PALETTE = [
    '#2563eb', '#16a34a', '#dc2626', '#9333ea',
    '#ea580c', '#0891b2', '#be185d', '#65a30d'
  ];

  const state = {
    locations: [],
    locationsById: {},
    paths: [],
    connectivity: { componentCount: 0, groups: [], locationComponent: {} },
    undoCount: 0,
    routes: null,
    selectedLocationId: null,
    connectivityView: false
  };

  const els = {
    tabButtons: document.querySelectorAll('.tab-btn'),
    viewDashboard: document.getElementById('viewDashboard'),
    viewVisualizer: document.getElementById('viewVisualizer'),
    backToDashboardBtn: document.getElementById('backToDashboardBtn'),

    statGraph: document.getElementById('statGraph'),
    statComponents: document.getElementById('statComponents'),
    statUndo: document.getElementById('statUndo'),

    trieSearchInput: document.getElementById('trieSearchInput'),
    clearSearchBtn: document.getElementById('clearSearchBtn'),
    trieDropdown: document.getElementById('trieDropdown'),

    startSelect: document.getElementById('startSelect'),
    destSelect: document.getElementById('destSelect'),
    policySelect: document.getElementById('policySelect'),
    swapBtn: document.getElementById('swapBtn'),
    findRouteBtn: document.getElementById('findRouteBtn'),
    presetPills: document.querySelectorAll('.preset-pill'),

    toggleConnViewBtn: document.getElementById('toggleConnViewBtn'),
    undoBtn: document.getElementById('undoBtn'),
    undoBtnCount: document.getElementById('undoBtnCount'),
    resetPathsBtn: document.getElementById('resetPathsBtn'),

    showShortestChk: document.getElementById('showShortestChk'),
    showAccessibleChk: document.getElementById('showAccessibleChk'),
    showBfsChk: document.getElementById('showBfsChk'),

    campusSvg: document.getElementById('campusSvg'),
    mapToast: document.getElementById('mapToast'),
    connectivityPanel: document.getElementById('connectivityPanel'),
    connCountText: document.getElementById('connCountText'),
    connGroupsList: document.getElementById('connGroupsList'),
    inspectorCard: document.getElementById('inspectorCard'),

    advisoryText: document.getElementById('advisoryText'),
    shortestBadge: document.getElementById('shortestBadge'),
    shortestMetrics: document.getElementById('shortestMetrics'),
    shortestBody: document.getElementById('shortestBody'),
    accessibleBadge: document.getElementById('accessibleBadge'),
    accessibleMetrics: document.getElementById('accessibleMetrics'),
    accessibleBody: document.getElementById('accessibleBody'),
    bfsBadge: document.getElementById('bfsBadge'),
    bfsMetrics: document.getElementById('bfsMetrics'),
    bfsBody: document.getElementById('bfsBody'),
    disclaimerText: document.getElementById('disclaimerText')
  };

  let toastTimer = null;
  function showToast(msg) {
    els.mapToast.textContent = msg;
    els.mapToast.classList.remove('hidden');
    if (toastTimer) clearTimeout(toastTimer);
    toastTimer = setTimeout(() => els.mapToast.classList.add('hidden'), 2600);
  }

  async function apiGet(url) {
    const res = await fetch(url);
    return res.json();
  }

  async function apiPost(url, payload) {
    const res = await fetch(url, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(payload || {})
    });
    return res.json();
  }

  function svgEl(tag, attrs) {
    const node = document.createElementNS('http://www.w3.org/2000/svg', tag);
    for (const [k, v] of Object.entries(attrs || {})) {
      node.setAttribute(k, String(v));
    }
    return node;
  }

  function switchTab(tabName) {
    els.tabButtons.forEach((b) => b.classList.toggle('active', b.dataset.tab === tabName));
    els.viewDashboard.classList.toggle('active', tabName === 'dashboard');
    els.viewVisualizer.classList.toggle('active', tabName === 'visualizer');
  }

  function updateHeaderStats() {
    els.statGraph.textContent = `${state.locations.length} / ${state.paths.length}`;
    els.statComponents.textContent = `Components: ${state.connectivity.componentCount}`;
    els.statUndo.textContent = `Undo: ${state.undoCount}`;
    els.undoBtnCount.textContent = String(state.undoCount);
    els.undoBtn.disabled = state.undoCount === 0;
  }

  function populateSelectors() {
    const sorted = [...state.locations].sort((a, b) => a.name.localeCompare(b.name));
    const prevStart = els.startSelect.value || 'cse_dept';
    const prevDest = els.destSelect.value || 'eee_dept';

    els.startSelect.innerHTML = '';
    els.destSelect.innerHTML = '';
    for (const loc of sorted) {
      const label = loc.dataSource === 'DEMO_PLACEHOLDER' ? `${loc.name} (demo)` : loc.name;
      els.startSelect.add(new Option(label, loc.id));
      els.destSelect.add(new Option(label, loc.id));
    }
    els.startSelect.value = prevStart;
    els.destSelect.value = prevDest;
  }

  function renderConnectivityPanel() {
    if (!state.connectivityView) {
      els.connectivityPanel.classList.add('hidden');
      return;
    }
    els.connectivityPanel.classList.remove('hidden');
    els.connCountText.textContent = String(state.connectivity.componentCount);
    els.connGroupsList.innerHTML = '';

    state.connectivity.groups.forEach((groupIds, idx) => {
      const color = COMP_PALETTE[idx % COMP_PALETTE.length];
      const chip = document.createElement('div');
      chip.className = 'conn-group-chip';
      chip.style.borderLeft = `4px solid ${color}`;
      const names = groupIds.map((id) => (state.locationsById[id] ? state.locationsById[id].name : id));
      const preview = names.length > 4
        ? `${names.slice(0, 4).join(', ')} (+${names.length - 4} more)`
        : names.join(', ');
      chip.textContent = `Group ${idx + 1} (${groupIds.length}): ${preview}`;
      els.connGroupsList.appendChild(chip);
    });
  }

  function renderInspector(locId) {
    const loc = state.locationsById[locId];
    if (!loc) {
      els.inspectorCard.innerHTML = '<div class="inspector-empty">Click any building or gate on the map (or search above) to inspect its accessibility details.</div>';
      return;
    }
    const compIdx = state.connectivity.locationComponent[loc.id];
    els.inspectorCard.innerHTML = `
      <div class="inspector-top">
        <div>
          <strong>${escapeHtml(loc.name)}</strong>
          <span class="mini-tag">(${escapeHtml(loc.id)} · ${escapeHtml(loc.type)} · Component #${compIdx + 1})</span>
          ${loc.description ? `<div class="ac-sub">${escapeHtml(loc.description)}</div>` : ''}
        </div>
        <div class="ac-actions">
          <button class="btn btn-outline btn-xs" id="inspSetStart">Set Start</button>
          <button class="btn btn-outline btn-xs" id="inspSetDest">Set Dest</button>
        </div>
      </div>
      <div class="inspector-flags">
        <span class="flag-chip">Entrance Ramp: <strong>${escapeHtml(loc.rampAvailable)}</strong></span>
        <span class="flag-chip">Stairs: <strong>${escapeHtml(loc.stairsAvailable)}</strong></span>
        <span class="flag-chip">Lift: <strong>${escapeHtml(loc.liftAvailable)}</strong></span>
      </div>
    `;
    document.getElementById('inspSetStart').onclick = () => {
      els.startSelect.value = loc.id;
      runRouteQuery();
    };
    document.getElementById('inspSetDest').onclick = () => {
      els.destSelect.value = loc.id;
      runRouteQuery();
    };
  }

  function pathColor(p) {
    if (p.isClosed) return '#94a3b8';
    if (state.connectivityView) {
      const compIdx = state.connectivity.locationComponent[p.from];
      return COMP_PALETTE[(compIdx || 0) % COMP_PALETTE.length];
    }
    if (p.stepFree === 'YES') return '#16a34a';
    if (p.stepFree === 'NO') return '#dc2626';
    return '#d97706';
  }

  function collectRoutePathIds(routeObj) {
    const map = {};
    if (routeObj && routeObj.found && Array.isArray(routeObj.orderedPaths)) {
      routeObj.orderedPaths.forEach((p) => { map[p.id] = true; });
    }
    return map;
  }

  function renderMap() {
    const svg = els.campusSvg;
    svg.innerHTML = '';

    // Background grid pattern
    const defs = svgEl('defs');
    const pat = svgEl('pattern', { id: 'dotGrid', width: 24, height: 24, patternUnits: 'userSpaceOnUse' });
    pat.appendChild(svgEl('circle', { cx: 12, cy: 12, r: 1, fill: '#cbd5e1' }));
    defs.appendChild(pat);
    svg.appendChild(defs);
    svg.appendChild(svgEl('rect', { x: 0, y: 0, width: 960, height: 600, fill: 'url(#dotGrid)' }));

    const shortSet = els.showShortestChk.checked && state.routes ? collectRoutePathIds(state.routes.shortest) : {};
    const accSet = els.showAccessibleChk.checked && state.routes ? collectRoutePathIds(state.routes.accessible) : {};
    const bfsSet = els.showBfsChk.checked && state.routes ? collectRoutePathIds(state.routes.fewestStops) : {};

    const highlightLayer = svgEl('g');
    const pathsLayer = svgEl('g');
    const labelsLayer = svgEl('g');
    const nodesLayer = svgEl('g');

    // Draw paths and route highlights
    for (const p of state.paths) {
      const a = state.locationsById[p.from];
      const b = state.locationsById[p.to];
      if (!a || !b) continue;

      const x1 = a.layoutX, y1 = a.layoutY;
      const x2 = b.layoutX, y2 = b.layoutY;

      // Highlight underlays (perpendicular slight offsets when multiple routes share an edge)
      const dx = x2 - x1;
      const dy = y2 - y1;
      const len = Math.hypot(dx, dy) || 1;
      const nx = -dy / len;
      const ny = dx / len;

      if (shortSet[p.id]) {
        highlightLayer.appendChild(svgEl('line', {
          x1: x1 + nx * 3.2, y1: y1 + ny * 3.2,
          x2: x2 + nx * 3.2, y2: y2 + ny * 3.2,
          stroke: 'rgba(37, 99, 235, 0.42)',
          'stroke-width': 9,
          'stroke-linecap': 'round'
        }));
      }
      if (accSet[p.id]) {
        highlightLayer.appendChild(svgEl('line', {
          x1: x1 - nx * 3.2, y1: y1 - ny * 3.2,
          x2: x2 - nx * 3.2, y2: y2 - ny * 3.2,
          stroke: 'rgba(5, 150, 105, 0.42)',
          'stroke-width': 9,
          'stroke-linecap': 'round'
        }));
      }
      if (bfsSet[p.id]) {
        highlightLayer.appendChild(svgEl('line', {
          x1, y1, x2, y2,
          stroke: '#9333ea',
          'stroke-width': 5.5,
          'stroke-dasharray': '7 6',
          'stroke-linecap': 'round',
          opacity: 0.78
        }));
      }

      // Clickable invisible hit target + visible path
      const hit = svgEl('line', { x1, y1, x2, y2, class: 'path-hit' });
      const title = svgEl('title');
      title.textContent = `${p.id}: ${a.name} ↔ ${b.name} (${p.distanceMeters} m, stepFree=${p.stepFree}${p.isClosed ? ', CLOSED' : ''}) — Click to ${p.isClosed ? 'reopen' : 'close'}`;
      hit.appendChild(title);
      hit.addEventListener('click', () => handleTogglePath(p.id));

      const vis = svgEl('line', {
        x1, y1, x2, y2,
        class: 'path-vis',
        stroke: pathColor(p),
        'stroke-width': p.isClosed ? 2.6 : 3.2,
        'stroke-dasharray': p.isClosed ? '6 5' : 'none',
        'stroke-linecap': 'round'
      });
      vis.style.pointerEvents = 'none';

      pathsLayer.appendChild(hit);
      pathsLayer.appendChild(vis);

      // Midpoint distance badge (and X if closed)
      const mx = (x1 + x2) / 2;
      const my = (y1 + y2) / 2;
      if (p.isClosed) {
        const badge = svgEl('g');
        badge.style.pointerEvents = 'none';
        badge.appendChild(svgEl('circle', { cx: mx, cy: my, r: 9, fill: '#fee2e2', stroke: '#dc2626', 'stroke-width': 1.5 }));
        const txt = svgEl('text', { x: mx, y: my + 3.5, 'text-anchor': 'middle', fill: '#991b1b', 'font-size': 10, 'font-weight': 800 });
        txt.textContent = '×';
        badge.appendChild(txt);
        labelsLayer.appendChild(badge);
      } else {
        const pill = svgEl('rect', {
          x: mx - 14, y: my - 8, width: 28, height: 14, rx: 4,
          fill: 'rgba(255,255,255,0.88)', stroke: '#e2e8f0', 'stroke-width': 0.8
        });
        pill.style.pointerEvents = 'none';
        const dTxt = svgEl('text', { x: mx, y: my + 2.2, 'text-anchor': 'middle', class: 'dist-pill-text' });
        dTxt.textContent = `${p.distanceMeters}m`;
        labelsLayer.appendChild(pill);
        labelsLayer.appendChild(dTxt);
      }
    }

    const startId = els.startSelect.value;
    const destId = els.destSelect.value;

    // Draw nodes
    for (const loc of state.locations) {
      const g = svgEl('g', { class: 'node-group' });
      const isStart = loc.id === startId;
      const isDest = loc.id === destId;
      const isSelected = loc.id === state.selectedLocationId;

      let fill = loc.type === 'GATE' ? '#0f766e' : '#1e293b';
      if (state.connectivityView) {
        const cIdx = state.connectivity.locationComponent[loc.id] || 0;
        fill = COMP_PALETTE[cIdx % COMP_PALETTE.length];
      } else if (loc.dataSource === 'DEMO_PLACEHOLDER') {
        fill = '#64748b';
      }

      if (isStart || isDest || isSelected) {
        g.appendChild(svgEl('circle', {
          cx: loc.layoutX, cy: loc.layoutY, r: 15,
          fill: 'none',
          stroke: isStart ? '#2563eb' : (isDest ? '#059669' : '#f59e0b'),
          'stroke-width': 3,
          'stroke-dasharray': isSelected && !isStart && !isDest ? '3 2' : 'none'
        }));
      }

      const circle = svgEl('circle', {
        cx: loc.layoutX, cy: loc.layoutY,
        r: loc.type === 'GATE' ? 10 : 9,
        class: 'node-circle',
        fill,
        stroke: '#ffffff',
        'stroke-width': 2.2
      });
      g.appendChild(circle);

      if (isStart || isDest) {
        const tag = svgEl('text', {
          x: loc.layoutX, y: loc.layoutY + 3.3,
          'text-anchor': 'middle', fill: '#fff', 'font-size': 9.5, 'font-weight': 800
        });
        tag.style.pointerEvents = 'none';
        tag.textContent = isStart && isDest ? 'S/D' : (isStart ? 'S' : 'D');
        g.appendChild(tag);
      }

      const labelY = loc.layoutY > 520 ? loc.layoutY - 15 : loc.layoutY + 20;
      const lbl = svgEl('text', {
        x: loc.layoutX, y: labelY,
        'text-anchor': 'middle',
        class: 'node-label'
      });
      lbl.textContent = shortenLabel(loc.name);
      g.appendChild(lbl);

      const t = svgEl('title');
      t.textContent = `${loc.name} (${loc.id}) — Ramp: ${loc.rampAvailable}, Stairs: ${loc.stairsAvailable}, Lift: ${loc.liftAvailable}`;
      g.appendChild(t);

      g.addEventListener('click', () => {
        state.selectedLocationId = loc.id;
        renderInspector(loc.id);
        renderMap();
      });

      nodesLayer.appendChild(g);
    }

    svg.appendChild(highlightLayer);
    svg.appendChild(pathsLayer);
    svg.appendChild(labelsLayer);
    svg.appendChild(nodesLayer);
  }

  function shortenLabel(name) {
    return name
      .replace(' Department', ' Dept')
      .replace('Engineering ', 'Engg ')
      .replace('Quadrangle (AIML & Biotech)', 'Quadrangle');
  }

  function renderSingleRouteCard(route, badgeEl, metricsEl, bodyEl, isBfs) {
    if (!route) return;
    if (route.found) {
      badgeEl.textContent = route.stepFreeConfidence === 'NOT_STEP_FREE'
        ? 'Not Step-Free'
        : (route.stepFreeConfidence === 'POSSIBLY_STEP_FREE' ? 'Possibly Step-Free' : 'Step-Free');
      badgeEl.className = 'status-badge ' + (
        route.stepFreeConfidence === 'CONFIRMED_STEP_FREE' ? 'ok' :
        (route.stepFreeConfidence === 'POSSIBLY_STEP_FREE' ? 'warn' : 'err')
      );

      const mins = route.segmentCount === 0 ? 0 : Math.max(1, Math.round(route.totalDistanceMeters / 70));
      metricsEl.innerHTML = `
        <span class="metric-chip">${Math.round(route.totalDistanceMeters)} m</span>
        <span class="metric-chip">~${mins} min</span>
        <span class="metric-chip">${route.segmentCount} ${isBfs ? 'stop(s)' : 'segment(s)'}</span>
      `;

      if (route.segmentCount === 0) {
        bodyEl.textContent = 'Start and destination are the same location (0 m).';
        return;
      }

      const ul = document.createElement('ul');
      ul.className = 'leg-list';
      route.orderedPaths.forEach((p, idx) => {
        const fromId = route.orderedLocationIds[idx];
        const toId = route.orderedLocationIds[idx + 1];
        const fromName = state.locationsById[fromId] ? state.locationsById[fromId].name : fromId;
        const toName = state.locationsById[toId] ? state.locationsById[toId].name : toId;
        const li = document.createElement('li');
        li.className = 'leg-item-row';
        li.innerHTML = `
          <div class="leg-top">
            <span>${idx + 1}. ${escapeHtml(fromName)} → ${escapeHtml(toName)}</span>
            <span>${p.distanceMeters} m</span>
          </div>
          <div class="leg-meta">${escapeHtml(p.id)} · stepFree: <strong>${escapeHtml(p.stepFree)}</strong></div>
        `;
        ul.appendChild(li);
      });
      bodyEl.innerHTML = '';
      bodyEl.appendChild(ul);
    } else {
      badgeEl.textContent = route.status;
      badgeEl.className = 'status-badge err';
      metricsEl.innerHTML = `<span class="metric-chip">No path</span>`;
      bodyEl.textContent = route.explanation || `Route failed with status ${route.status}.`;
    }
  }

  function renderRouteComparison(data) {
    state.routes = data;
    els.advisoryText.textContent = data.advisory;
    renderSingleRouteCard(data.shortest, els.shortestBadge, els.shortestMetrics, els.shortestBody, false);
    renderSingleRouteCard(data.accessible, els.accessibleBadge, els.accessibleMetrics, els.accessibleBody, false);
    renderSingleRouteCard(data.fewestStops, els.bfsBadge, els.bfsMetrics, els.bfsBody, true);
    renderMap();
  }

  async function runRouteQuery() {
    const startId = els.startSelect.value;
    const destId = els.destSelect.value;
    const policy = els.policySelect.value;
    if (!startId || !destId) return;

    const data = await apiPost('/api/route', { startId, destId, policy });
    renderRouteComparison(data);
  }

  async function handleTogglePath(pathId) {
    const res = await apiPost('/api/paths/toggle', { pathId });
    if (!res.ok) {
      showToast(res.error || 'Failed to toggle path');
      return;
    }
    const idx = state.paths.findIndex((p) => p.id === pathId);
    if (idx >= 0) state.paths[idx] = res.path;
    state.connectivity = res.connectivity;
    state.undoCount = res.undoCount;
    updateHeaderStats();
    renderConnectivityPanel();
    showToast(`${res.path.isClosed ? 'Closed' : 'Reopened'} ${pathId} (${res.path.from} ↔ ${res.path.to})`);
    await runRouteQuery();
  }

  async function handleUndo() {
    const res = await apiPost('/api/paths/undo', {});
    if (!res.ok) {
      showToast(res.error || 'Nothing to undo');
      return;
    }
    const idx = state.paths.findIndex((p) => p.id === res.path.id);
    if (idx >= 0) state.paths[idx] = res.path;
    state.connectivity = res.connectivity;
    state.undoCount = res.undoCount;
    updateHeaderStats();
    renderConnectivityPanel();
    showToast(`Undo: restored ${res.path.id} to ${res.path.isClosed ? 'CLOSED' : 'OPEN'}`);
    await runRouteQuery();
  }

  async function handleResetPaths() {
    await apiPost('/api/paths/reset', {});
    await loadCampus(false);
    showToast('All paths restored to default state');
    await runRouteQuery();
  }

  async function handleSearchInput() {
    const q = els.trieSearchInput.value.trim();
    if (!q) {
      els.trieDropdown.classList.add('hidden');
      els.trieDropdown.innerHTML = '';
      return;
    }
    const data = await apiGet(`/api/search?q=${encodeURIComponent(q)}`);
    els.trieDropdown.innerHTML = '';
    if (!data.results || data.results.length === 0) {
      els.trieDropdown.innerHTML = `<div class="ac-item"><span class="ac-sub">No matching building or gate for "${escapeHtml(q)}"</span></div>`;
      els.trieDropdown.classList.remove('hidden');
      return;
    }
    for (const loc of data.results) {
      const row = document.createElement('div');
      row.className = 'ac-item';
      row.innerHTML = `
        <div class="ac-main">
          <strong>${escapeHtml(loc.name)}</strong>
          <span class="ac-sub">${escapeHtml(loc.id)} · Ramp: ${escapeHtml(loc.rampAvailable)} · Lift: ${escapeHtml(loc.liftAvailable)}</span>
        </div>
        <div class="ac-actions">
          <button class="btn btn-outline btn-xs" data-act="start">Start</button>
          <button class="btn btn-outline btn-xs" data-act="dest">Dest</button>
        </div>
      `;
      row.addEventListener('click', (e) => {
        const act = e.target && e.target.dataset ? e.target.dataset.act : null;
        if (act === 'start') {
          els.startSelect.value = loc.id;
          runRouteQuery();
        } else if (act === 'dest') {
          els.destSelect.value = loc.id;
          runRouteQuery();
        } else {
          state.selectedLocationId = loc.id;
          renderInspector(loc.id);
          renderMap();
        }
        els.trieDropdown.classList.add('hidden');
      });
      els.trieDropdown.appendChild(row);
    }
    els.trieDropdown.classList.remove('hidden');
  }

  async function loadCampus(initSelectors = true) {
    const data = await apiGet('/api/campus');
    state.locations = data.locations || [];
    state.locationsById = {};
    for (const l of state.locations) state.locationsById[l.id] = l;
    state.paths = data.paths || [];
    state.connectivity = data.connectivity || { componentCount: 0, groups: [], locationComponent: {} };
    state.undoCount = data.undoCount || 0;

    if (data.metadata && data.metadata.disclaimer) {
      els.disclaimerText.textContent = data.metadata.disclaimer;
    }
    if (initSelectors) populateSelectors();
    updateHeaderStats();
    renderConnectivityPanel();
    renderMap();
  }

  function escapeHtml(str) {
    return String(str || '')
      .replace(/&/g, '&amp;')
      .replace(/</g, '&lt;')
      .replace(/>/g, '&gt;')
      .replace(/"/g, '&quot;');
  }

  function bindEvents() {
    els.tabButtons.forEach((b) => b.addEventListener('click', () => switchTab(b.dataset.tab)));
    els.backToDashboardBtn.addEventListener('click', () => switchTab('dashboard'));

    els.findRouteBtn.addEventListener('click', runRouteQuery);
    els.startSelect.addEventListener('change', runRouteQuery);
    els.destSelect.addEventListener('change', runRouteQuery);
    els.policySelect.addEventListener('change', runRouteQuery);

    els.swapBtn.addEventListener('click', () => {
      const tmp = els.startSelect.value;
      els.startSelect.value = els.destSelect.value;
      els.destSelect.value = tmp;
      runRouteQuery();
    });

    els.presetPills.forEach((pill) => {
      pill.addEventListener('click', () => {
        els.startSelect.value = pill.dataset.start;
        els.destSelect.value = pill.dataset.dest;
        els.policySelect.value = pill.dataset.policy;
        runRouteQuery();
      });
    });

    els.toggleConnViewBtn.addEventListener('click', () => {
      state.connectivityView = !state.connectivityView;
      els.toggleConnViewBtn.classList.toggle('active', state.connectivityView);
      renderConnectivityPanel();
      renderMap();
    });

    els.undoBtn.addEventListener('click', handleUndo);
    els.resetPathsBtn.addEventListener('click', handleResetPaths);

    els.showShortestChk.addEventListener('change', renderMap);
    els.showAccessibleChk.addEventListener('change', renderMap);
    els.showBfsChk.addEventListener('change', renderMap);

    els.trieSearchInput.addEventListener('input', handleSearchInput);
    els.clearSearchBtn.addEventListener('click', () => {
      els.trieSearchInput.value = '';
      els.trieDropdown.classList.add('hidden');
      els.trieDropdown.innerHTML = '';
    });
    document.addEventListener('click', (e) => {
      if (!e.target.closest('.search-box-wrap')) {
        els.trieDropdown.classList.add('hidden');
      }
    });
  }

  async function init() {
    bindEvents();
    await loadCampus(true);
    await runRouteQuery();
  }

  init().catch((err) => {
    console.error(err);
    els.advisoryText.textContent = 'Failed to load campus data from C++ backend: ' + err.message;
  });
})();
