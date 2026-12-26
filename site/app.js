'use strict';

document.documentElement.classList.add('js');

(function () {
  // Reveal sections as they scroll into view. Without IntersectionObserver everything
  // becomes visible immediately. If JS is disabled, CSS keeps all content visible.
  var revealItems = Array.prototype.slice.call(document.querySelectorAll('.reveal'));
  if ('IntersectionObserver' in window) {
    var observer = new IntersectionObserver(function (entries) {
      entries.forEach(function (entry) {
        if (entry.isIntersecting) {
          entry.target.classList.add('in');
          observer.unobserve(entry.target);
        }
      });
    }, { threshold: 0.08, rootMargin: '0px 0px -5% 0px' });
    revealItems.forEach(function (el) { observer.observe(el); });
  } else {
    revealItems.forEach(function (el) { el.classList.add('in'); });
  }

  // Screenshot lightbox.
  var lightbox = document.getElementById('lightbox');
  var lightboxImg = document.getElementById('lightboxImg');
  var lightboxCaption = document.getElementById('lightboxCaption');
  var closeBtn = document.getElementById('lightboxClose');
  var lastFocused = null;

  function openLightbox(figure) {
    var img = figure.querySelector('img');
    if (!img || !lightbox) return;
    lastFocused = document.activeElement;
    lightboxImg.src = img.currentSrc || img.src;
    lightboxImg.alt = img.alt || '';
    lightboxCaption.textContent = figure.getAttribute('data-caption') || '';
    lightbox.hidden = false;
    document.body.style.overflow = 'hidden';
    if (closeBtn) closeBtn.focus();
  }

  function closeLightbox() {
    if (!lightbox || lightbox.hidden) return;
    lightbox.hidden = true;
    lightboxImg.src = '';
    document.body.style.overflow = '';
    if (lastFocused && typeof lastFocused.focus === 'function') lastFocused.focus();
  }

  var shots = Array.prototype.slice.call(document.querySelectorAll('.shot'));
  shots.forEach(function (figure) {
    figure.setAttribute('role', 'button');
    figure.setAttribute('tabindex', '0');
    figure.addEventListener('click', function () { openLightbox(figure); });
    figure.addEventListener('keydown', function (event) {
      if (event.key === 'Enter' || event.key === ' ') {
        event.preventDefault();
        openLightbox(figure);
      }
    });
  });

  if (closeBtn) closeBtn.addEventListener('click', closeLightbox);
  if (lightbox) {
    lightbox.addEventListener('click', function (event) {
      if (event.target === lightbox) closeLightbox();
    });
  }
  document.addEventListener('keydown', function (event) {
    if (event.key === 'Escape') closeLightbox();
  });

  // Copy the SHA-256 checksum.
  var copyBtn = document.getElementById('copyHash');
  var shaEl = document.getElementById('sha256');
  function legacyCopy(text) {
    var area = document.createElement('textarea');
    area.value = text;
    area.setAttribute('readonly', '');
    area.style.position = 'fixed';
    area.style.opacity = '0';
    document.body.appendChild(area);
    area.select();
    var ok = false;
    try { ok = document.execCommand('copy'); } catch (e) { ok = false; }
    document.body.removeChild(area);
    return ok;
  }
  function flashCopied(ok) {
    if (!copyBtn) return;
    var old = copyBtn.getAttribute('data-label') || copyBtn.textContent;
    copyBtn.setAttribute('data-label', old);
    copyBtn.textContent = ok ? '已复制' : '请手动复制';
    window.setTimeout(function () { copyBtn.textContent = old; }, 1600);
  }
  if (copyBtn && shaEl) {
    copyBtn.addEventListener('click', function () {
      var text = shaEl.textContent.trim();
      if (navigator.clipboard && window.isSecureContext) {
        navigator.clipboard.writeText(text).then(function () { flashCopied(true); }, function () { flashCopied(legacyCopy(text)); });
      } else {
        flashCopied(legacyCopy(text));
      }
    });
  }
})();
