/*
 * dmod in a browser - the page as dmodOS shows it, without dmodOS. On the device dmod.prop / get / set / onchange / emit are the properties and
 * the events of the view (what the application sets and is told); the conversion does not run this file. Here a few lines play the part of
 * the application, so that the page can be designed in a browser: it shows the keys the way calc.c would.
 */
(function () {
    const props = {};
    const listeners = {};
    function set(name, value) {
        if (props[name] === value) return;
        props[name] = value;
        (listeners[name] || []).forEach(fn => fn());
    }
    let text = '0';
    window.dmod = {
        prop(name, initial) { if (!(name in props)) props[name] = initial; return props[name]; },
        get(name) { return props[name]; },
        set(name, value) { props[name] = value; },
        onchange(name, fn) { (listeners[name] = listeners[name] || []).push(fn); },
        emit(name, value) {
            console.log('emit', name, value);
            if (name !== 'press') return;
            const k = String.fromCharCode(value);
            if (k === 'c') { text = '0'; set('expr', ''); }
            else if (/[0-9.]/.test(k)) { text = (text === '0' && k !== '.') ? k : text + k; }
            set('text', text);
        },
    };
})();
