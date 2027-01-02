(() => {
  // Profile views from High Wire, with a fixed build and lighting for each outfit.
  const outfits = {
    hoodie: {
      shoulder: 1.50, hip: -3.60, leg: 1.02, sleeve: .99, swing: 1.54, bounce: .31, build: .9203,
      hair: "#8d8586", skin: "#a98d82", trousers: "#3d4e63", sleeves: "#6b5262",
      highlight: "#927e8d", hem: "#714758"
    },
    overcoat: {
      shoulder: 1.48, hip: -4.10, leg: .94, sleeve: .96, swing: 1.10, bounce: .16, build: .9878,
      hair: "#5c5154", skin: "#8e7b79", trousers: "#42414c", sleeves: "#79595b",
      highlight: "#9f8587", hem: "#87534e"
    },
    puffer: {
      shoulder: 1.62, hip: -3.55, leg: 1.10, sleeve: 1.18, swing: 1.28, bounce: .19, build: 1.0706,
      hair: "#4c4c58", skin: "#8e7b79", trousers: "#353846", sleeves: "#4d5466",
      highlight: "#768091", hem: "#414a5f"
    }
  };

  // At constant speed the landing point moves back by one step span during contact.
  const span = 4.5;
  function pose(phase, contact) {
    const feet = [0, 1].map(i => {
      const elapsed = (phase + i) % 2;
      const hip = (2 * i - 1) * .12;
      const mark = hip + span * (.5 - elapsed / contact);
      if (elapsed < contact) return { hip, mark, x: mark, lift: 0 };
      const t = (elapsed - contact) / (2 - contact);
      return {
        hip, mark, x: hip + span * (t * t * (3 - 2 * t) - .5),
        lift: 4 * t * (1 - t) * (.78 + .8 * (1 - contact))
      };
    });
    const stride = (1 + .4 * (1 - contact)) * Math.sin(Math.PI * (phase - .5 * contact));
    return { feet, stride };
  }

  function line(ctx, color, width, x, y, x2, y2) {
    ctx.beginPath();
    ctx.moveTo(x, y);
    ctx.lineTo(x2, y2);
    ctx.strokeStyle = color;
    ctx.lineWidth = width;
    ctx.stroke();
  }

  function block(ctx, color, x, y, w, h, radius) {
    ctx.beginPath();
    ctx.roundRect(x, y, w, h, radius);
    ctx.fillStyle = color;
    ctx.fill();
  }

  function ellipse(ctx, color, x, y, rx, ry) {
    ctx.beginPath();
    ctx.ellipse(x, y, rx, ry, 0, 0, Math.PI * 2);
    ctx.fillStyle = color;
    ctx.fill();
  }

  function paint(ctx, outfit, { feet, stride }, stage, comparison = false) {
    const style = outfits[outfit];
    const pack = outfit === "hoodie";
    const coat = outfit === "overcoat";
    const detailed = !(comparison && outfit === "puffer");
    const shoulder = style.shoulder * style.build * .76;
    const bob = style.bounce * Math.abs(stride) - .6 * Math.min(feet[0].lift, feet[1].lift);
    const top = style.hip - 3.17 + bob;
    const bottom = style.hip + bob + (coat ? 1.99 : .65);
    const lean = (pack ? .27 : .13) * Math.abs(stride);

    function shadow(x, y, spread, ratio, opacity) {
      ctx.save();
      ctx.translate(x, y);
      ctx.scale(spread / ratio, spread);
      const shade = ctx.createRadialGradient(0, 0, 0, 0, 0, 1);
      shade.addColorStop(0, "#090916");
      shade.addColorStop(1, "#09091600");
      ctx.globalAlpha = opacity;
      ctx.fillStyle = shade;
      ctx.fillRect(-1, -1, 2, 2);
      ctx.restore();
    }

    shadow(0, .45, 1.25, .34, .68);
    if (detailed) {
      for (const { x, lift } of feet) {
        const contact = Math.max(0, 1 - lift / .78);
        if (contact > 0) shadow(x + .28, .42, .56, .45, .78 * contact * contact * (3 - 2 * contact));
      }
    }
    for (const { hip, x, lift } of feet) {
      const width = style.leg * style.build;
      if (detailed && lift > 0) {
        const knee = (hip + x) / 2 + lift;
        const height = (style.hip - lift) / 2;
        line(ctx, style.trousers, width, hip, style.hip, knee, height);
        line(ctx, style.trousers, width, knee, height, x, -lift);
      } else {
        line(ctx, style.trousers, width, hip, style.hip, x, -lift);
      }
      if (detailed) line(ctx, "#302d3c", .71, x - .15, .15 - lift, x + .71, .15 - lift);
    }
    if (stage < 2) return;

    function arm(side) {
      const bag = coat && comparison && side === 1;
      const reach = (bag ? .33 : style.swing) * stride;
      const start = lean + side * shoulder * .14;
      const lift = .28 * reach * reach;
      const x = start - side * reach + .21;
      const y = top + 3.42 - lift;
      const width = style.sleeve * style.build;
      if (bag) {
        for (const offset of [-.35, .35]) line(ctx, "#775445", .21, x, y, x + offset, y + .65);
        block(ctx, "#a48972", x - .83, y + .56, 1.66, 1.91, .18);
      }
      if (detailed) {
        const elbow = (start + x) / 2 - .35;
        const bend = top + 2.29 - .26 * lift;
        line(ctx, style.sleeves, width, start, top + .92, elbow, bend);
        line(ctx, style.sleeves, width * .92, elbow, bend, elbow + .8 * (x - elbow), bend + .8 * (y - bend));
        ellipse(ctx, style.skin, x, y, .33, .33);
      } else {
        line(ctx, style.sleeves, width, start, top + .92, x, y);
      }
    }
    arm(-1);
    if (stage < 3) return;

    const fabric = ctx.createLinearGradient(0, top, 0, bottom);
    fabric.addColorStop(0, style.highlight);
    fabric.addColorStop(1, style.hem);
    block(ctx, fabric, -shoulder, top, shoulder * 2, bottom - top, .95);
    if (coat) {
      const flare = shoulder + .22 + .46 * Math.abs(stride);
      ctx.beginPath();
      ctx.moveTo(shoulder, top + 2.24);
      ctx.quadraticCurveTo(shoulder, bottom - 1, flare, bottom);
      ctx.quadraticCurveTo(0, bottom + .38, -flare, bottom);
      ctx.quadraticCurveTo(-shoulder, bottom - 1, -shoulder, top + 2.24);
      ctx.fill();
      line(ctx, "#a48972", .55, -.28 * shoulder, top + .3, -.69 * shoulder, top + 1.94);
      line(ctx, "#a48972", .73, -.8 * shoulder, top + .28, .8 * shoulder, top + .28);
    } else if (pack) {
      line(ctx, style.sleeves, 1.64, -1.08, top + .4, .08, top + .4);
    } else if (detailed) {
      for (const seam of [1.2, 2.04, 2.88])
        line(ctx, style.sleeves, .18, .13 - shoulder, top + seam, shoulder - .13, top + seam);
    }
    if (stage < 4) return;
    if (pack) {
      const center = -shoulder - .22;
      block(ctx, "#775445", center - .68, top + .64, 1.36, 2.97, .57);
      block(ctx, "#60728a", center - .544, top + 2, 1.088, 1.39, .35);
    }
    if (stage < 5) return;
    arm(1);
    if (stage < 6) return;

    ctx.save();
    ctx.translate(.36 + lean, top - .8);
    if (pack || coat) block(ctx, style.hair, -1.44, -.94, 2.12, coat ? 2.2 : 2.89, .74);
    line(ctx, style.hair, 2, 0, -.2, 0, .1);
    line(ctx, style.skin, 1.49, .38, 0, .38, .4);
    line(ctx, style.hair, 1.04, -.42, -.61, .42, -.52);
    if (outfit === "puffer") ellipse(ctx, style.hair, -.79, -1.07, .59, .59);
    ctx.restore();
  }

  function setup(demo) {
    const outfit = demo.dataset.outfit;
    const canvas = demo.querySelector("canvas");
    const ctx = canvas.getContext("2d");
    const stage = demo.closest(".sequence")?.querySelector(".choices input");
    demo.append(document.getElementById("walk-controls").content.cloneNode(true));
    const toggle = demo.querySelector("button");
    const [play, pause] = toggle.children;
    const [gait, speed] = demo.querySelectorAll("select");
    const slider = demo.querySelector("input");
    const scale = canvas.height / 12.5;
    const width = canvas.width / scale;
    ctx.setTransform(scale, 0, 0, scale, canvas.width / 2, 10.6 * scale);
    ctx.lineCap = "round";

    const light = ctx.createLinearGradient(0, -10.6, 0, -.9);
    light.addColorStop(0, "#293a4a");
    light.addColorStop(.58, "#708aa8");
    light.addColorStop(1, "#bccfed");
    const pavement = ctx.createLinearGradient(0, -.9, 0, 1.9);
    pavement.addColorStop(0, "#708aa8");
    pavement.addColorStop(1, "#242c37");

    let phase = { hoodie: .14, overcoat: 1, puffer: .66 }[outfit];
    let cadence, contact;
    function draw() {
      const motion = pose(phase, contact);
      ctx.fillStyle = light;
      ctx.fillRect(-width / 2, -10.6, width, 12.5);
      if (stage && stage.valueAsNumber < 6) {
        // Wash out the complete figure to leave a faint guide behind the current layer.
        paint(ctx, outfit, motion, 6);
        ctx.globalAlpha = .8;
        ctx.fillStyle = light;
        ctx.fillRect(-width / 2, -10.6, width, 12.5);
        ctx.globalAlpha = 1;
      }
      ctx.fillStyle = pavement;
      ctx.fillRect(-width / 2, -.9, width, 2.8);
      const repeat = 2 * span / contact;
      for (let x = -phase * span / contact - repeat; x < width / 2 + 2; x += repeat)
        line(ctx, "#101d2d3d", .05, x, -.9, x - 1.4, 1.9);

      if (stage) {
        paint(ctx, outfit, motion, stage.valueAsNumber);
        for (const foot of motion.feet) {
          for (let x = foot.mark + .28 - repeat; x < width / 2 + 1; x += repeat)
            line(ctx, "#ffd18a", .12, x - .57, .67, x + .57, .67);
        }
      } else {
        for (const side of [-1, 1]) {
          ctx.save();
          ctx.translate(side * width / 4, 0);
          paint(ctx, outfit, motion, 6, side === 1);
          ctx.restore();
        }
      }
      slider.value = phase * 500;
      slider.setAttribute("aria-valuetext", Math.round(phase * 50) + "%");
    }

    function changeGait() {
      const pace = gait.value === "walk" ? 2 : 6.7;
      cadence = Math.min(pace, 3.35 + .16 * Math.max(0, pace - 3.35));
      contact = cadence / pace;
      draw();
    }

    let previous, frame;
    function tick(now) {
      phase = (phase + Math.max(0, now - previous) / 1000 * cadence * Number(speed.value)) % 2;
      previous = now;
      draw();
      frame = requestAnimationFrame(tick);
    }
    function setPlaying(playing) {
      play.hidden = playing;
      pause.hidden = !playing;
      cancelAnimationFrame(frame);
      if (playing) {
        previous = performance.now();
        frame = requestAnimationFrame(tick);
      }
    }

    toggle.addEventListener("click", () => setPlaying(!play.hidden));
    slider.addEventListener("input", () => {
      setPlaying(false);
      phase = slider.valueAsNumber / 500;
      draw();
    });
    gait.addEventListener("change", changeGait);
    stage?.addEventListener("input", draw);
    document.addEventListener("visibilitychange", () => {
      if (document.hidden) setPlaying(false);
    });
    new IntersectionObserver(([entry]) => {
      if (!entry.isIntersecting) setPlaying(false);
    }).observe(demo);
    changeGait();
  }

  for (const demo of document.querySelectorAll(".walk-demo")) setup(demo);
})();
