// the example's two takes. a take loads the page, waits until it is ready, lets the film roll and tells what happens
module.exports = {
  async light(D) {
    await D.load({ at: 0 });
    await D.ready('window.lamp');
    await D.roll();
    D.words('The lamp and its page');
    await D.hold(0.5);
    D.say('a1');
    await D.said(0.3);

    D.say('a2');
    D.words('The lamp and its page', 'Pull <b>LIGHT</b> down');
    D.camera(700, 520, 1.25);
    const knob = await D.place('#knob');
    await D.drag(knob, [knob[0], knob[1] + 190], 1600);
    await D.said(0.4);
    D.whole();
    await D.click('#power');
    await D.hold(0.8);
    await D.click('#power');
    await D.hold(0.6);
  },

  async name(D) {
    await D.load({ at: 11 });                          // about where it begins in the film: the page's clock goes on
    await D.ready('window.lamp');
    await D.page('lamp.set({ light: 0.17 });');        // as the take before left it
    await D.roll();
    D.words('Its name', 'Type it, press <b>SAVE</b>');
    D.say('b1');
    await D.click('#name');
    await D.type('Owl');
    await D.click('#save');
    await D.stepTill('lamp.name === "Owl"');
    await D.said(0.3);
    await D.finger(0.5, 0.75);                         // a finger on the lamp's own screen, and what it does
    await D.page('lamp.set({ light: 1 });');
    await D.hold(0.4);
    D.fingerAway();
    await D.hold(1);
    D.go({ end: 1, device: 0, window: 0, words: 0, arrow: 0 }, 700);
    await D.hold(4);
  },
};
