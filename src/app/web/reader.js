// Yomu reader page script.
// Runs inside every spine document (injected by the yomu:// scheme handler).
// Talks to the C++ ReaderSession through QWebChannel (object "reader").
//
// Positions are character offsets into the concatenated text nodes of <body>
// (script/style excluded) — the exact same definition as
// yomu::text::visibleText() in C++, so locations survive font/size changes and
// can be computed on the C++ side for search, bookmarks and progress.
(function () {
    'use strict';

    if (window.yomu) return;

    const XHTML_NS = 'http://www.w3.org/1999/xhtml';
    const yomu = (window.yomu = {});

    let bridge = null;
    let spine = -1;
    let page = 0;
    let pageCount = 1;
    let pageWidth = 1;
    let animate = true;
    let highlights = [];
    let index = null;      // { nodes: Text[], starts: number[], total }
    let geometry = null;   // cached per-node horizontal extents for this layout
    let reportTimer = 0;
    let animFrame = 0;
    let wheelAccum = 0;
    let wheelLock = 0;
    let selectionTimer = 0;

    // ---------------------------------------------------------------- text index

    function isSkipped(node) {
        for (let p = node.parentNode; p && p !== document.body; p = p.parentNode) {
            const n = (p.localName || '').toLowerCase();
            if (n === 'script' || n === 'style' || n === 'head') return true;
        }
        return false;
    }

    function buildIndex() {
        const nodes = [];
        const starts = [];
        let total = 0;
        if (document.body) {
            const walker = document.createTreeWalker(
                document.body,
                NodeFilter.SHOW_TEXT | NodeFilter.SHOW_CDATA_SECTION,
                { acceptNode: (n) => (isSkipped(n) ? NodeFilter.FILTER_REJECT : NodeFilter.FILTER_ACCEPT) });
            for (let n = walker.nextNode(); n; n = walker.nextNode()) {
                nodes.push(n);
                starts.push(total);
                total += n.data.length;
            }
        }
        index = { nodes, starts, total };
        geometry = null;
    }

    function nodeIndexForOffset(offset) {
        const s = index.starts;
        let lo = 0, hi = s.length - 1, ans = 0;
        while (lo <= hi) {
            const mid = (lo + hi) >> 1;
            if (s[mid] <= offset) { ans = mid; lo = mid + 1; } else hi = mid - 1;
        }
        return ans;
    }

    /** Offset of a DOM boundary point (container, offset) in the text index. */
    function offsetOfPoint(container, off) {
        if (!index) buildIndex();
        if (container.nodeType === Node.TEXT_NODE || container.nodeType === Node.CDATA_SECTION_NODE) {
            const i = index.nodes.indexOf(container);
            if (i >= 0) return index.starts[i] + Math.min(off, container.data.length);
        }
        // Element boundary: first indexed text node at or after the point.
        const range = document.createRange();
        range.setStart(container, off);
        range.collapse(true);
        for (let i = 0; i < index.nodes.length; i++) {
            const r = document.createRange();
            r.selectNodeContents(index.nodes[i]);
            if (range.compareBoundaryPoints(Range.START_TO_START, r) <= 0) return index.starts[i];
        }
        return index.total;
    }

    // ---------------------------------------------------------------- layout

    function px(name, fallback) {
        const v = parseFloat(getComputedStyle(document.documentElement).getPropertyValue(name));
        return isNaN(v) ? fallback : v;
    }

    function ensureLayoutStyle() {
        let el = document.getElementById('yomu-layout');
        if (!el) {
            el = document.createElementNS(XHTML_NS, 'style');
            el.id = 'yomu-layout';
            (document.head || document.documentElement).appendChild(el);
        }
        return el;
    }

    function layout() {
        if (!index) buildIndex();
        const W = window.innerWidth;
        const H = window.innerHeight;
        const mx = px('--yomu-margin-x', 48);
        const my = px('--yomu-margin-y', 40);
        const columns = Math.max(1, Math.round(px('--yomu-columns', 1)));
        const gap = 2 * mx;
        const colWidth = Math.max(80, (W - 2 * mx - (columns - 1) * gap) / columns);
        const contentHeight = Math.max(100, H - 2 * my);
        ensureLayoutStyle().textContent =
            'html{height:' + H + 'px !important;width:' + W + 'px !important;margin:0 !important;padding:0 !important;' +
            'overflow:hidden !important;}' +
            'body{box-sizing:content-box !important;height:' + contentHeight + 'px !important;' +
            'margin:' + my + 'px ' + mx + 'px !important;padding:0 !important;max-width:none !important;' +
            'min-width:0 !important;width:' + (W - 2 * mx) + 'px !important;overflow:visible !important;' +
            'column-width:' + colWidth + 'px !important;column-gap:' + gap + 'px !important;' +
            'column-fill:auto !important;column-count:auto !important;position:static !important;' +
            'transform:none !important;}' +
            'img,svg,video{max-height:' + (contentHeight - 4) + 'px !important;}';
        pageWidth = W;

        let end = document.getElementById('yomu-end');
        if (!end && document.body) {
            end = document.createElementNS(XHTML_NS, 'span');
            end.id = 'yomu-end';
            document.body.appendChild(end);
        }
        // Force layout then measure the column holding the end marker.
        const scrollX = scroller().scrollLeft;
        const rect = end ? end.getBoundingClientRect() : { left: 0 };
        const absLeft = rect.left + scrollX;
        pageCount = Math.max(1, Math.floor(Math.max(0, absLeft - 1) / W) + 1);
        geometry = null;
    }

    function scroller() {
        return document.scrollingElement || document.documentElement;
    }

    // Horizontal extents of each text node in absolute (scrolled) coordinates.
    function ensureGeometry() {
        if (geometry) return geometry;
        const sx = scroller().scrollLeft;
        const range = document.createRange();
        const left = new Array(index.nodes.length);
        const right = new Array(index.nodes.length);
        for (let i = 0; i < index.nodes.length; i++) {
            range.selectNodeContents(index.nodes[i]);
            const rects = range.getClientRects();
            if (!rects.length) { left[i] = NaN; right[i] = NaN; continue; }
            let l = Infinity, r = -Infinity;
            for (const rc of rects) {
                if (rc.width === 0 && rc.height === 0) continue;
                l = Math.min(l, rc.left + sx);
                r = Math.max(r, rc.right + sx);
            }
            left[i] = l === Infinity ? NaN : l;
            right[i] = r === -Infinity ? NaN : r;
        }
        geometry = { left, right };
        return geometry;
    }

    function charLeft(node, k) {
        const range = document.createRange();
        const len = node.data.length;
        if (len === 0) return NaN;
        const a = Math.min(k, len - 1);
        range.setStart(node, a);
        range.setEnd(node, a + 1);
        const rects = range.getClientRects();
        for (const rc of rects) {
            if (rc.width > 0 || rc.height > 0) return rc.left + scroller().scrollLeft;
        }
        return NaN;
    }

    /** First text offset whose glyph lies at or right of x (absolute). */
    function firstOffsetFrom(x) {
        if (!index || !index.nodes.length) return 0;
        const g = ensureGeometry();
        for (let i = 0; i < index.nodes.length; i++) {
            if (isNaN(g.right[i]) || g.right[i] <= x + 1) continue;
            const node = index.nodes[i];
            if (g.left[i] >= x - 1) return index.starts[i];
            // Node straddles the boundary: binary search the first char at/after x.
            let lo = 0, hi = node.data.length - 1, ans = node.data.length - 1;
            while (lo <= hi) {
                const mid = (lo + hi) >> 1;
                const cl = charLeft(node, mid);
                if (!isNaN(cl) && cl >= x - 1) { ans = mid; hi = mid - 1; } else lo = mid + 1;
            }
            return index.starts[i] + ans;
        }
        return index.total;
    }

    function pageOfX(x) {
        return Math.max(0, Math.min(pageCount - 1, Math.floor((x + 1) / pageWidth)));
    }

    function pageOfOffset(offset) {
        if (!index || !index.nodes.length) return 0;
        offset = Math.max(0, Math.min(offset, index.total));
        let i = nodeIndexForOffset(offset);
        // Collapsed whitespace has no box: move forward to something visible.
        for (; i < index.nodes.length; i++) {
            const node = index.nodes[i];
            const k = Math.max(0, offset - index.starts[i]);
            const x = charLeft(node, k);
            if (!isNaN(x)) return pageOfX(x);
            offset = index.starts[i + 1] || offset;
        }
        return pageCount - 1;
    }

    // ---------------------------------------------------------------- navigation

    function setScroll(x, smooth) {
        const el = scroller();
        cancelAnimationFrame(animFrame);
        if (!smooth || !animate) {
            el.scrollLeft = x;
            return;
        }
        const from = el.scrollLeft;
        const dist = x - from;
        const duration = 260;
        const t0 = performance.now();
        const ease = (t) => 1 - Math.pow(1 - t, 3);
        const step = (now) => {
            const t = Math.min(1, (now - t0) / duration);
            el.scrollLeft = from + dist * ease(t);
            if (t < 1) animFrame = requestAnimationFrame(step);
        };
        animFrame = requestAnimationFrame(step);
    }

    function goToPage(n, smooth) {
        page = Math.max(0, Math.min(pageCount - 1, n));
        setScroll(page * pageWidth, smooth);
        report();
    }

    function report() {
        clearTimeout(reportTimer);
        reportTimer = setTimeout(() => {
            if (!bridge || !index) return;
            const start = firstOffsetFrom(page * pageWidth);
            const end = page + 1 < pageCount ? firstOffsetFrom((page + 1) * pageWidth) : index.total;
            bridge.jsRelocated(spine, start, Math.max(start, end), page, pageCount);
        }, 30);
    }

    function applyTarget(t) {
        t = t || { type: 'start' };
        let p = 0;
        if (t.type === 'offset') {
            p = pageOfOffset(t.offset || 0);
        } else if (t.type === 'end') {
            p = pageCount - 1;
        } else if (t.type === 'fragment' && t.id) {
            const el = document.getElementById(t.id) || document.getElementsByName(t.id)[0];
            if (el) {
                const r = el.getBoundingClientRect();
                p = pageOfX(r.left + scroller().scrollLeft);
                el.classList.add('yomu-flash');
                setTimeout(() => el.classList.remove('yomu-flash'), 1800);
            }
        }
        goToPage(p, false);
    }

    yomu.next = function () {
        if (page < pageCount - 1) goToPage(page + 1, true);
        else if (bridge) bridge.jsBoundary(1);
    };

    yomu.prev = function () {
        if (page > 0) goToPage(page - 1, true);
        else if (bridge) bridge.jsBoundary(-1);
    };

    yomu.goTo = function (target) {
        applyTarget(target);
    };

    /** Forces a new compositor frame (used when the window is shown again). */
    yomu.repaint = function () {
        const el = scroller();
        const x = el.scrollLeft;
        document.documentElement.classList.toggle('yomu-repaint');
        requestAnimationFrame(() => {
            el.scrollLeft = x + 1;
            requestAnimationFrame(() => {
                el.scrollLeft = x;
                document.documentElement.classList.toggle('yomu-repaint');
            });
        });
    };

    yomu.setAnimation = function (on) {
        animate = !!on;
    };

    /** Replace the user stylesheet and re-paginate, keeping the reading position. */
    yomu.setStyle = function (css) {
        const keep = index ? firstOffsetFrom(page * pageWidth) : 0;
        let el = document.getElementById('yomu-user-css');
        if (!el) {
            el = document.createElementNS(XHTML_NS, 'style');
            el.id = 'yomu-user-css';
            (document.head || document.documentElement).appendChild(el);
        }
        el.textContent = css;
        relayout(keep);
    };

    function relayout(keepOffset) {
        layout();
        page = pageOfOffset(keepOffset);
        scroller().scrollLeft = page * pageWidth;
        report();
    }

    // ---------------------------------------------------------------- highlights

    function unwrapHighlights() {
        const spans = document.querySelectorAll('span.yomu-hl');
        if (!spans.length) return;
        spans.forEach((s) => {
            const parent = s.parentNode;
            while (s.firstChild) parent.insertBefore(s.firstChild, s);
            parent.removeChild(s);
        });
        document.body.normalize();
    }

    function wrapRange(start, end, h) {
        // Collect the text node pieces covering [start, end).
        const pieces = [];
        for (let i = nodeIndexForOffset(start); i < index.nodes.length; i++) {
            const ns = index.starts[i];
            const node = index.nodes[i];
            const ne = ns + node.data.length;
            if (ns >= end) break;
            const a = Math.max(start, ns) - ns;
            const b = Math.min(end, ne) - ns;
            if (b > a) pieces.push({ node, a, b });
        }
        for (const p of pieces) {
            let node = p.node;
            if (p.b < node.data.length) node.splitText(p.b);
            if (p.a > 0) node = node.splitText(p.a);
            // Don't wrap whitespace-only fragments between blocks (invalid in tables etc.).
            if (!node.data.trim() && node.parentNode && /^(table|tbody|thead|tr|ul|ol)$/i.test(node.parentNode.localName))
                continue;
            const span = document.createElementNS(XHTML_NS, 'span');
            span.className = 'yomu-hl';
            span.setAttribute('data-id', h.id);
            span.setAttribute('data-color', h.color || 'yellow');
            if (h.note) span.setAttribute('data-note', '1');
            node.parentNode.insertBefore(span, node);
            span.appendChild(node);
        }
    }

    yomu.setHighlights = function (list) {
        highlights = Array.isArray(list) ? list : [];
        const keep = index ? firstOffsetFrom(page * pageWidth) : 0;
        unwrapHighlights();
        buildIndex();
        // Wrap from last to first so earlier offsets stay valid while splitting.
        const sorted = highlights.slice().sort((x, y) => y.start - x.start);
        for (const h of sorted) {
            if (h.end > h.start) {
                wrapRange(h.start, h.end, h);
                buildIndex();
            }
        }
        geometry = null;
        if (pageWidth > 1) {
            page = pageOfOffset(keep);
            scroller().scrollLeft = page * pageWidth;
        }
    };

    // ---------------------------------------------------------------- selection

    function selectionInfo() {
        const sel = window.getSelection();
        if (!sel || sel.rangeCount === 0 || sel.isCollapsed) return null;
        const range = sel.getRangeAt(0);
        if (!document.body.contains(range.commonAncestorContainer)) return null;
        const text = sel.toString();
        if (!text.trim()) return null;
        const start = offsetOfPoint(range.startContainer, range.startOffset);
        const end = offsetOfPoint(range.endContainer, range.endOffset);
        const rects = range.getClientRects();
        let r = range.getBoundingClientRect();
        // Anchor the popup to the first line of the selection.
        if (rects.length) r = rects[0];
        return { start, end, text, x: r.left, y: r.top, w: r.width, h: r.height };
    }

    function reportSelection() {
        if (!bridge) return;
        const s = selectionInfo();
        if (s && s.end > s.start) bridge.jsSelection(spine, s.start, s.end, s.text, s.x, s.y, s.w, s.h);
        else bridge.jsSelection(spine, -1, -1, '', 0, 0, 0, 0);
    }

    yomu.clearSelection = function () {
        const sel = window.getSelection();
        if (sel) sel.removeAllRanges();
    };

    // ---------------------------------------------------------------- input

    function onClick(e) {
        if (e.button !== 0) return;
        const sel = window.getSelection();
        if (sel && !sel.isCollapsed) return;
        const hl = e.target.closest ? e.target.closest('span.yomu-hl') : null;
        if (hl && bridge) {
            const r = hl.getBoundingClientRect();
            bridge.jsHighlightTapped(hl.getAttribute('data-id'), r.left, r.top, r.width, r.height);
            e.preventDefault();
            return;
        }
        if (e.target.closest && e.target.closest('a[href]')) return; // the view handles navigation
        const x = e.clientX / window.innerWidth;
        if (x < 0.22) yomu.prev();
        else if (x > 0.78) yomu.next();
        else if (bridge) bridge.jsTap('center');
    }

    function onWheel(e) {
        e.preventDefault();
        const now = Date.now();
        if (now < wheelLock) return;
        const d = Math.abs(e.deltaX) > Math.abs(e.deltaY) ? e.deltaX : e.deltaY;
        wheelAccum += d;
        if (Math.abs(wheelAccum) >= 40) {
            if (wheelAccum > 0) yomu.next();
            else yomu.prev();
            wheelAccum = 0;
            wheelLock = now + 280;
        }
    }

    function onKey(e) {
        if (e.ctrlKey || e.altKey || e.metaKey) return;
        switch (e.key) {
        case 'ArrowRight': case 'PageDown': case 'ArrowDown':
            yomu.next(); break;
        case ' ':
            if (e.shiftKey) yomu.prev(); else yomu.next();
            break;
        case 'ArrowLeft': case 'PageUp': case 'ArrowUp':
            yomu.prev(); break;
        case 'Home':
            goToPage(0, true); break;
        case 'End':
            goToPage(pageCount - 1, true); break;
        case 'Escape':
            if (bridge) bridge.jsKey('Escape');
            break;
        default:
            return;
        }
        e.preventDefault();
    }

    // ---------------------------------------------------------------- startup

    function reveal() {
        document.documentElement.classList.add('yomu-ready');
    }

    function start(init) {
        spine = init.spine;
        animate = init.animate !== false;
        if (init.css !== undefined) {
            const el = document.getElementById('yomu-user-css');
            if (el && el.textContent !== init.css) el.textContent = init.css;
        }
        buildIndex();
        layout();
        if (init.highlights && init.highlights.length) {
            yomu.setHighlights(init.highlights);
            layout();
        }
        applyTarget(init.target);
        reveal();
    }

    function connect() {
        if (typeof QWebChannel === 'undefined' || !window.qt || !qt.webChannelTransport) {
            // Not inside Yomu (or channel unavailable): plain paginated view.
            buildIndex();
            layout();
            reveal();
            return;
        }
        new QWebChannel(qt.webChannelTransport, (channel) => {
            bridge = channel.objects.reader;
            bridge.jsReady(location.href, (json) => {
                let init = {};
                try { init = JSON.parse(json || '{}'); } catch (e) { init = {}; }
                start(init);
            });
        });
    }

    function onReady() {
        document.addEventListener('click', onClick, true);
        document.addEventListener('wheel', onWheel, { passive: false });
        document.addEventListener('keydown', onKey, true);
        document.addEventListener('mouseup', () => {
            clearTimeout(selectionTimer);
            selectionTimer = setTimeout(reportSelection, 10);
        });
        document.addEventListener('selectionchange', () => {
            const sel = window.getSelection();
            if (sel && sel.isCollapsed && bridge) {
                clearTimeout(selectionTimer);
                selectionTimer = setTimeout(reportSelection, 60);
            }
        });
        window.addEventListener('resize', () => {
            const keep = index ? firstOffsetFrom(page * pageWidth) : 0;
            requestAnimationFrame(() => relayout(keep));
        });
        // Re-paginate once web fonts and images have loaded.
        const relayoutKeep = () => { if (index && pageWidth > 1) relayout(firstOffsetFrom(page * pageWidth)); };
        if (document.fonts && document.fonts.ready) document.fonts.ready.then(relayoutKeep);
        window.addEventListener('load', relayoutKeep);
        // Never leave the page invisible if something goes wrong.
        setTimeout(reveal, 1500);
        connect();
    }

    if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', onReady);
    else onReady();
})();
