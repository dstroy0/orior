# Notes on the sources the millennium workbook names

Each source has a section. A note gives the page or section of the source and what it says there.
It also gives the entry of the workbook or the research paper that it bears on. A note quotes only
what the page shows. Text from a PDF loses some mathematics. A note that depends on a formula says
whether a reader checked the formula on the rendered page.

## Lienstromberg, Schiffer and Schubert, arXiv:2312.03546v2

Read from the LaTeX source arXiv gives for v2, sections 1 to 9, with the macros of `1main.tex`.

- Section 1, system (1.1). The paper works on the torus $\mathbb{T}_d$, "which might be seen as the
  cube with periodic boundary conditions". It says that this is "assumed for technical reasons",
  and that most of the results "should still hold true for Lipschitz domains". Thus the paper that
  the workbook cites for a magnitude in place of a constant keeps the box. Bears on Proposition 6
  and on the entry "Never put the fluid in a box".
- Section 1, after (1.3). "Although many liquids and gases, such as water and air, may reasonably
  be considered Newtonian, many real fluids are in fact non-Newtonian." The paper holds water to
  be Newtonian and does not test it. Bears on the open entry "Friction is not linear, anywhere".
  The source does not support that entry for water.
- Section 1, the power law $\mu(|\varepsilon|) = \mu_0|\varepsilon|^{p-2}$, $p > 1$. Here $1<p<2$
  is shear thinning, $p>2$ is shear thickening, and $p=2$ is Newtonian. The paper names the Ellis
  law (their (1.4)) as a better model for shear-thinning fluids. That law is Newtonian at low and
  high shear.
- Section 1, the functional $I_\eta$. It carries an extra term $\tfrac{C_4}{4}|\nabla u|^4$. The
  authors call it "quite unphysical and only used for the mathematical analysis". They say that
  small $p$ needs it, "even for the Newtonian case $p=2$ in three dimensions".
- Theorem A (their Theorem 2.7): for $p > 2d/(d+2)$, minimizers converge weakly to a Leray--Hopf
  solution. Theorem B (their Theorem 5.2): for $p > (3d+2)/(d+2)$, which is $11/5$ when $d=3$,
  and $W$ strictly convex, the convergence is strong and the limit obeys the energy equality.
  This agrees with the research paper.
- Section 1, closing paragraph. For $p > (3d+2)/(d+2)$, the existence of solutions that obey an
  energy equality "can be traced back to Ladyshenskaya". The paper cites Lady1, Lady2 and Lady3.
  It adds: "Even in the Newtonian case, it is still unclear whether there exists a solution
  obeying an energy equality even for very regular initial data." This agrees with the research
  paper.
- Section 2.1, the potential $W$. The stress is $\sigma = -\pi\,\mathrm{id} + DW(\varepsilon) =
  -\pi\,\mathrm{id} + 2\mu(|\varepsilon|)\varepsilon$, which the paper calls "generalised
  Newtonian". The viscosity depends on $|\varepsilon|$ alone. No temperature and no bulk viscosity
  enter, and $\mathrm{div}\,u = 0$ stays. The workbook's table lists the terms to put back. The
  paper puts back one of them, a dropped dependence, and leaves out the others.
- Section 2.1, notation. The paper uses $(u\cdot\nabla)u$ and $\mathrm{div}(u\otimes u)$ as one
  term, "due to the incompressibility condition".
- Section 2.1, the potential for the Ellis law (their (1.4)) has $p = (\alpha+1)/\alpha$, and
  $\mu(s) \sim \mu_0\min\{1, (\mu_0 s/\tau_{1/2})^{(1-\alpha)/\alpha}\}$. The Ellis law is
  Newtonian at low shear and a power law at high shear, with $p < 2$ there.
- Section 2.2, Proposition 2.4. For $p > (3d+2)/(d+2)$ every Leray--Hopf solution is an energy
  solution. In $d = 3$ the threshold is $11/5$; in $d = 2$ it is $2$.
- Section 2.3. Its initial value has zero mean, "without loss of generality since other averages
  can also be considered, e.g. by a change of coordinates". A Galilean change removes a uniform
  drift on the torus.
- Sections 2.4 to 3.2: interpolation, minimizers, Euler--Lagrange equations, a priori bounds. The
  bounds are uniform in $\eta$ and hold on the torus. Nothing here bears on a workbook entry.
- Section 3.3, opening. The authors give a proof under an extra $L_\infty$ bound on
  $\nabla u_\eta$, "for the purpose of exposition". They say that "such a bound is not true in
  reality".
- Section 3.3, the viscous term. A step identifies the limit of the viscous term. That step "is
  clear if $DW$ is a linear function, meaning that the fluid is Newtonian". For a constant
  viscosity this term is linear. Once the viscosity varies, the same term needs the hard part of
  the paper.
- Section 3.3, Lemma 3.6 (their label `lukaspodolski`). Weak convergence on a bounded domain fails
  through oscillations or concentrations. The authors state that their identity (claim
  `baumgart`) "fails for $p < \tfrac{3d+2}{d+2}$ if the additional
  $L_{\infty}((0,\infty);V^1_{\infty})$ bound is dropped".
- Section 4, the general proof by solenoidal Lipschitz truncation. It is technical and has no
  physical content. Nothing here bears on a workbook entry.
- Section 5, opening. For a non-Newtonian fluid, oscillations "will likely destroy" weak
  convergence of the viscous term. Concentrations do not. Existence results trace to Ladyzhenskaya
  and Lions, and non-uniqueness to Buckmaster and Vicol (their BV19, BMS).
- Section 5, after Lemma 5.1. A convex potential with $W(\varepsilon) = 0$ for $|\varepsilon| < R$
  gives zero shear stress at low rates of strain. There the equation is the incompressible Euler
  equation, which "allows for oscillations" (their DL09). The paper assumes strict convexity to
  exclude this.
- Section 5, before Theorem 5.3. For $2d/(d+2) < p < (3d+2)/(d+2)$, the energy equality "is not
  automatically satisfied, as the flow might develop anomalous dissipation". The Newtonian case
  $p = 2$ in three dimensions lies in this range. Bears on Proposition 5 of the research paper. It
  also bears on the entry "An unbounded value is a sign that an assumption has left the fluid".
  The source names the same gap in its own terms, and does not call it a sign of anything.
- Section 5, Remark 5.4. The authors write that "it seems that we \emph{do not} need the
  stabilising term (e.g. for $p \geq 4$)". The uniqueness of Leray--Hopf solutions for
  $p < (3d+2)/(d+2)$ "is still an open problem" (their BV19). For Newtonian fluids, the weak
  convergence of $DW$ is "trivial" because $DW$ is linear.
- Appendix, the truncation. Maximal functions, Whitney cubes, a partition of unity, and a potential
  $\mathrm{curl}^*$ that keeps the divergence zero. It is technical and has no physical content.
- Bibliography (`1main.bbl`). Ladyzhenskaya: Trudy Mat. Inst. Steklov. 102 (1967) 85--104; Zap.
  Nauchn. Sem. LOMI 7 (1968) 126--154; *The mathematical theory of viscous incompressible flow*,
  Gordon and Breach (1969). Buckmaster and Vicol, Ann. of Math. 189 (2019) 101--144.

What changes. The research paper and the workbook hold two things. This paper keeps a magnitude
where equation (1) keeps a constant. It proves the energy equality for $p > 11/5$. Both are
correct.

The workbook does not say three things, and it should. The paper keeps the periodic box
"for technical reasons". It treats water as Newtonian. For the range that holds $p = 2$ in three
dimensions, it says that the flow "might develop anomalous dissipation".

## Barber, Hiller, Löfstedt, Putterman and Weninger, Physics Reports 281 (1997)

Read from the text layer of the scanned PDF, which is an optical reading of the page. The
equations do not survive it; a note that rests on an equation says so.

- Section 1. In sonoluminescence "the resulting fluid mechanical motion sets up a transformation
  of the sound energy into degrees of freedom, visible photons, which are not describable by the
  original equations of fluid mechanics." The source gives a concentration of the acoustic energy
  density of twelve orders of magnitude. Bears on I11 and on the thesis of the research paper's
  chapters. In its own words, the source says that the motion leaves what the continuum equations
  describe.
- Section 1, Fig. 1. The flash lasts under 50 ps, and the acoustic spike that goes out lasts under
  20 ns. The max radius is about 45 µm, and the drive about 1.2 atm. Air in water gives about
  $2\times10^5$ photons per flash.
- Section 1. Light intensity rises a hundredfold from 40 °C to 0 °C. Matches the workbook row.
- Section 2. "A magnetic stirrer accelerates the degassing by creating turbulent voids which
  increase the area of the fluid/gas interface." A stirrer opens voids in the liquid. Bears on I7
  and I8, on the stirrer and the bottom of a column.
- Section 2. The sealed cylindrical resonator removes the free surface; a NiCr wire boils the
  liquid locally to seed a bubble.
- Section 3. The bubble wall collapses at about Mach 4, relative to the ambient speed of sound in
  the gas. The acceleration that stops it exceeds $10^{11}\,g$, which a reader checked on the
  rendered page 78. Figure 10 there gives $R_c/R_0 \le 1/8$. The flash comes within 500 ps of the
  minimum radius. The van der Waals hard core of the gas limits the minimum radius.
- Section 4. Except for about 200 ns near the minimum radius, the wall speed is under a tenth of
  the gas sound speed. For 99.5 percent of the cycle, low-Mach hydrodynamics describes the motion.
  The paper uses the Rayleigh--Plesset equation (their (5)). Fits take an effective damping of
  0.04 g/(cm s), four times the tabulated viscosity of pure water, "due to impurities in the
  water". They take a surface tension of 50 dyne/cm.
- Section 4, the collapse. Near the minimum radius the timescale is about a hundred picoseconds.
  That is "outside of the validity of the hydrodynamic approximations which led to the derivation
  of the RP equation". The authors add: "while the RP is rich in mathematical implications at these
  parameters, it misses the physics essential to SL."
- Section 4, later. Bears on the entry "An unbounded value is a sign that an assumption has left
  the fluid". At the moment of collapse, this source names a fluid equation that goes past its own
  validity. The wall reaches a speed comparable to the speed of sound. Then "more complete
  equations of state (or microscopic theories) and nonlinear dynamics must be employed."
- Section 4, Fig. 17. The acoustic pulse that goes out is about 3 atm at 1 mm. After a correction
  for spreading, it is over 6000 atm at the point of emission. Only 0.01 percent of the acoustic
  drive input leaves as light.
- Section 4. The asymmetry between slow expansion and fast collapse "sets the arrow of time for the
  SL process". The empirical criterion for light: the collapse reaches Mach 1 relative to the
  sound speed in air at the ambient radius, which gives $R_{\max}/R_0 \approx 10$. In Figure 19,
  the expansion ratio rises from 3.5 to 9 across the threshold. Bears on I1, on alignment. Here an
  expansion ratio sets the threshold, and the source does not name phase alignment as the cause.
- Section 4. Surface tension is small in the bubble dynamics except for small bubbles. In small
  bubbles it can suppress the onset of light, because the expansion ratio stays under its critical
  value.
- Section 5. A small percentage of noble gas is essential. Pure N$_2$, pure O$_2$ and 80:20 give
  no stable signal, and air is 1 percent argon. The doping effect in oxygen "indicates that we are
  here dealing with the physics of atoms and plasmas as opposed to, say, effects of chemical
  reactions". Bears on I12: the source places the light in the physics of atoms and plasmas.
- Section 6. Diffusion of gas sets the ambient radius of a bubble that bounces. For air in water,
  the SL bubble violates the diffusion prediction by about a factor of 50. That points to "an as
  yet undetermined mass flow process".
- Section 6, Figs. 26 to 37. At higher partial pressures, noble-gas bubbles grow each cycle. Then
  they "somehow become unstable and split off microbubbles", which show as glitches in the phase of
  the flash.
- Section 6, the mass flow. The authors' "logical, but unproven, deduction" is an unknown
  non-diffusive mass flow. One candidate is gas that the shock carries off as it goes out, and
  another is a macroscopic mass convection cell that breaks the spherical symmetry. They suggest
  that the extra flux comes with the acoustic spike that goes out, and that the mechanism "lies
  outside chemistry". Bears on I2 and on the chain to microcavitation. A bubble that emits light
  sheds microbubbles, and the source calls that a mass flow that it cannot yet explain.
- Section 6, Fig. 32. In a bubble that bounces and emits no light, the max temperature at collapse
  is about 1000 K.
- Section 6. A quiescent 5 µm air bubble dissolves in about a third of a second (Epstein and
  Plesset). An SL bubble decays in about a tenth of a second after the sound stops.
- Section 7. In non-aqueous fluids the light is weaker, and the bubble jitters a few mm. In every
  fluid tried, the light rises as the temperature falls. For air in water it rises by over a factor
  of 100 from 40 °C to −6 °C. This goes with a higher drive level that the bubble survives.
- Section 7, room temperature. The authors write: "It seems to be fortunate happenstance for the
  discovery of SL that room temperature is not 20 °C hotter."
- Section 7, pressure. A static pressure of one atmosphere gives the max stable SL. At a quarter
  atmosphere, the concentration of energy would be an order of magnitude over the Section 1
  estimate. The source reports SL down to a third of an atmosphere. At 4 to 5 atm, tap water gives
  stable SL. Bears on I6 and I9, pressure as the second shared variable, and on the row that says
  nine of thirteen rows carry temperature.
- Section 7. Solubility "does not appear to be of crucial importance". The fluid's vapor pressure
  and dielectric constant may matter. The authors propose helium in liquid argon as a simple test
  system, "if it were attempted".
- Section 8. The spectrum is broadband, with no spectral lines at 10 nm resolution. It rises into
  the ultraviolet down to 190 nm, almost 6.5 eV, where water cuts it off. Water does not become
  transparent again until the X-ray range. Swan lines of excited carbon are absent.
- Section 8, the helium peak. The spectra may be windows on one shape. Then helium at 20 °C would
  peak above 150 eV, and "the existence of such energetic photons cannot be ruled out
  experimentally at this time".
- Section 8, what it bears on. Bears on I11: the light is broadband, with no set of lines to name
  a source.
- Section 9. The flash is shorter than 50 ps. The jitter between flashes is under 50 ps, better
  than a part per million of the acoustic period. The resonator's quality factor is about 1000.
  The brightest signal has over $10^7$ photons per flash, a peak power over 100 mW.
- Section 9, transient SL. Clouds of cavitating bubbles give transient SL with spectral lines
  (Frenzel and Schultes 1934). Is it the same physics as a single trapped bubble? That "remains
  to be seen". Bears on I1 and on the seiche analogy. The source calls the regularity of the
  clockwork "surely remarkable", and does not give alignment as its cause.
- Section 10. Neon SL shows none of the lines of a neon discharge. "The absence of lines in SL
  strongly suggests that the SL bubble is very hot and/or very stressed so that the comparison with
  other luminescence phenomena may be misleading. One can wonder if in fact SL is a thermal
  phenomenon and if its correct name would have been 'sonoincandescence'."
- Section 10, the candidates. The candidate mechanisms are blackbody radiation and
  chemiluminescence. Another is bremsstrahlung from free electrons in a gas hot enough to ionize but
  rarefied enough to be transparent. Adiabatic compression heats the gas to 5000 to 10000 K. That
  "does not focus energy sufficiently" to explain the ultraviolet spectrum. Bears directly on I11
  and I12: heat and light together, with ionization of the gas as a candidate.
- Section 10, the shock model. The supersonic inward wall launches a shock into the gas. The
  Guderley similarity solution of the Euler equations neglects viscosity. In it, the shock's Mach
  number goes to infinity as the shock reaches the origin. Behind the shock $T/T_0 \approx M^2$,
  and on the rebound the gas heats again, to roughly $M^4$. The similarity solution "is invalidated
  when ionization effects become important".
- Section 10, what the shock model bears on. Bears on the research paper's thesis. A fluid equation
  with a term dropped, viscosity, gives an infinite value at a point. The source says that the
  physics leaves the equation before the value reaches the infinity.
- Section 10, scaling estimates. For $M = 4.3$ and $R_0 = 4.5$ µm: $T \approx 10^5$ K, shock radius
  0.15 µm, about 100 ps. For $M = 24$: radius 30 Å, 0.3 ps, $T \approx 10^8$ K, "hot enough for
  fusion if it happened in a deuterium bubble". Does the shock hold itself together down to such
  radii? That "remains to be seen", and "the shock surface has not yet been experimentally
  detected". A reader checked the exponents and equations (53) to (58) on the rendered page 127.
- Section 10, bremsstrahlung. "The temperatures reached by the shock heating suggest that the gas
  in the bubble forms a dense ionized region. The free electrons released by the heating will
  accelerate and radiate light as they collide with the ions." With $M = 4$ and ionization near
  unity, the model gives about $10^7$ eV per flash, "in rather good agreement with experiment".
  The authors add that the model needs corrections for "a dense cold plasma".
- Section 10, what bremsstrahlung bears on. Bears on I12. The source states that the gas in the
  bubble is ionized, a plasma, and that the light is radiation from its free electrons. The source
  calls this model "the most complete candidate". It says that the model "is, however, far from
  satisfactory".
- Section 10. "Since the light emission occurs as a (mathematical) singularity is forming, any
  transport process which a theorist chooses to incorporate in this model can affect the result."
- Section 10, what the singularity bears on. Bears on the research paper's thesis. Of a
  singularity as it forms in a real fluid, the source says that the terms kept or dropped decide
  the answer.
- Section 10. A 20 T magnetic field leaves SL relatively the same. Whether Planck's constant enters
  is open. The source lists Schwinger's zero-point proposal, and Unruh radiation, whose powers are
  too small by many orders. It also lists discharge from charge separation, which it compares to
  ball lightning. Last, it lists fracto- or triboluminescence from a gas shell that cracks.
- Section 11. The flash is uniform over a spherical shell, from a region smaller than its own
  wavelength. The source explains a 7 percent dipole in the angular correlation by a 20 percent
  ellipticity of the bubble. The dipole has a memory as long as the free decay of the sound field.
  In the narrow state, the upper bound on the ellipticity is about 3 percent.
- Section 11, spherical harmonics. The source expands shape perturbations in spherical harmonics
  $a_\ell(t)$ (their (64)). The collapse is Rayleigh--Taylor stable, with growth of at most a
  factor of 3. Viscosity damps the harmonics between flashes in under 1 µs. "Therefore, there no
  usable energy is stored inside the bubble during a cycle."
- Section 11, what the harmonics bear on. Bears on the spherical-harmonics entry of the first
  observation and on I1. The source reads the shape of the collapse from spherical harmonics. It
  finds that no energy of shape carries from one cycle to the next.
- Section 11. The upper threshold of SL is due "either to some other hydrodynamic instability or to
  an event occurring at the moment of collapse which is not describable by the hydrodynamics".
  The source leaves jets, pinch-off, anomalous diffusion and resonator imperfections open.
- Section 12. "We do not yet know the complete set of experimental parameters that must be
  controlled so as to render experiments on SL reproducible from lab to lab." Of four quartz
  spheres alike to one percent, one gives a poor resonance and unstable light. In air, the
  resistance of pure water drops within minutes, and damping and surface tension change with it.
  Hydrogen and deuterium spectra in heavy water fit a black body at 6000 K, and may come from an
  impurity.
- Section 12, what it bears on. Bears on I9 and on transitivity. One laboratory can reproduce the
  phenomenon, but other laboratories cannot yet reproduce it, and the source says why. The authors
  write: "Pending the ascendancy of a falsifiable theory, the next set of SL discoveries might
  instead be driven by engineering improvements."
- References. Frenzel and Schultes, Z. phys. Chem. B27 (1934) 421; Guderley, Luftfahrtforschung 19
  (1942) 302; Rayleigh, Phil. Mag. 34 (1917) 94; Plesset, J. Appl. Mech. 16 (1949) 277;
  Prosperetti, Quart. Appl. Math. 34 (1977) 339; Schwinger, PNAS 90 (1993) 2105, 7285.

What changes. The workbook scored I11 on the abstract and section 1, and that score stands. I12
gains a source that a reader obtained and read. Section 10 states that the gas forms "a dense
ionized region", whose free electrons radiate the light. It names this "the most complete
candidate", and calls it far from satisfactory.

That is the source's statement of the claim, short of a measurement. The workbook is to score I12
on it, and it still wants the measurement of Flannigan and Suslick. Section 10 also gives the
research paper a second instance, beside Proposition 5, of a fluid equation that reaches an
infinity at a point. There the source says that the physics leaves the equation.

## Duraiswami, arXiv:2609.17642v1 (15 September 2026)

*Self-similar swirl between contracting porous walls: the GD1998 exact Navier--Stokes solution
revisited in the similarity variables of the OpenAI 2026 forced blow-up construction.* A reader
found it in a search for the 0.7 nanometer report, and read all 31 pages from the text layer. A
reader checked the quotes against the paper's LaTeX source of v1 from arXiv.

- Abstract. The study asks two questions. Is the forced construction computable? Does it relate to
  an experiment? The answer: "the blow-up is energetically free, the anomalous factor
  $\tau^{-h}$ is $1.4$ at $\tau=10^{-15}$, and the first continuum assumption to fail is
  cavitation in a liquid and compressibility in a gas, both while $\tau^{-h}$ is within $12\%$ of
  unity."
- Section 1. It says that "a real fluid leaves the equations' description long before the
  singularity; and nothing here bears on the unforced equations that engineering practice solves".
- Section 2. "The proof was produced by an automated system and is accompanied by a Lean 4
  formalization; as of 12 September 2026 there was no refereed independent verification."
- Section 7. The author imposes the moment identities of the construction. They show that the
  identities "cannot be met by a core symmetric about the dividing plane". Thus the core is an
  axial through-flow.
- Section 7, the cone condition. The cone condition of the construction is Rayleigh's centrifugal
  criterion with axial shear. It puts the annulus at similarity radii of order $10^{20}$. That is
  "a statement about the asymptotic regime of the proof, not about a flow one could compute or
  build".
- Section 7, axis pressure deficit. The deficit $\Pi(0,0) - \Pi(\infty,0)$ is $0.34$ to $0.61$
  times $u_{\max}^2$ for the computed profiles.
- Section 8, Table 7. In the core, the peak swirl velocity goes as $\tau^{-1/2-h}$, and the core
  radius as $\tau^{1/2}$. The kinetic energy goes as $\tau^{1/2-3h}$ and goes to zero. The
  dissipation rate goes as $\tau^{-1/2-3h}$, with a finite time integral. These agree with the
  research paper's Proposition 5. The paper says: "The blow-up is energetically free."
- Section 8, which continuum assumption fails first. "In a liquid it is cavitation, at a core
  radius near a millimeter for laboratory scales; in a gas it is compressibility, near thirty
  micrometers; molecular scales are never reached."
- Section 8, water. Take water with an initial swirl of 1 m/s at a radius of 1 cm. The axis deficit
  reaches one atmosphere at $u \approx 10$ m/s, 12.8 to 17.1 m/s on the computed profiles. The
  core radius is then 0.6 to 1 mm. The paper finds that "Viscous heating is negligible there". Over
  the rest of the collapse, the temperature rise is "of order 50 J/kg / 4·10³ J/(kg K) ≈ 0.01 K".
- Section 8, scales. "Molecular scales (0.3 nm) lie eight decades below the initial radius and
  seven below the inception radius."
- Section 8, air. In air, the Knudsen number for a mean free path of 68 nm reaches $10^{-2}$ at
  7 µm, and $10^{-1}$ at 0.7 µm.
- Section 8, the realization. "Physically realized, the forced blow-up is a cavitating vortex in a
  liquid and a shocking one in a gas".
- Section 8, the experiment. A swirl chamber with porous walls that move toward collapse. Its
  observables are the inception of cavitation on the axis, and the loss of the steady state at the
  fold.
- Section 9. "Nothing found suggests that the mechanism is reachable in a flow one computes or
  builds, and the forced theorem says nothing about the unforced equations of engineering
  practice".

What changes.

1. The 0.7 nanometer report. This source is the nearest that a reader found, and it does not say
   it. It puts the first failure in water at cavitation near a millimeter. It gives 0.3 nm as the
   molecular scale. It gives 68 nm and 0.7 µm only for the mean free path and the Knudsen number in
   air. The report's "0.7 nanometers" and "70 nanometers" read as these two air figures, with
   their units changed. The entry stays "by report", and its source is still not found. Record
   this source beside the entry, as one that bears on it and does not support it.
2. The scaling estimate of the first workbook chapter. Above $U^* \approx 110$ m/s at 20 °C, the
   estimate makes the dropped viscosity term equal to the kept one. This source puts cavitation in
   water at 10 to 17 m/s. It puts the temperature rise from viscous heat at 0.01 K. On these
   numbers the fluid cavitates well below $U^*$. In water, cavitation comes first, before the
   dropped temperature term matters. The estimate stays theory. Enter this source beside it.
3. Transitivity and I9. This source proposes the laboratory realization that the author asked
   about. It predicts that the realization shows axis cavitation, a known phenomenon, and no
   blowup. That agrees with the author's claim that vessels do not show the breakdown. It also
   gives the reason in the source's terms: the fluid leaves the equation first.
4. Microcavitation as the culmination of the chain. The source names cavitation as what a real
   liquid does with the forced singularity. This bears on the chain in the terms-to-put-back
   chapter and on I2.

## Flannigan and Suslick, Nature 434 (2005) 52--55

*Plasma formation and temperature measurement during single-bubble cavitation*, the published
pages from the Zenodo record 895438, read from the text layer, 4 pages. The two-column layout
mixes in the next characters on the same pages. These notes take this character alone.

- Opening. Single-bubble sonoluminescence "results from extreme temperatures and pressures achieved
  during bubble compression; calculations have predicted the existence of a hot, optically opaque
  plasma core with consequent bremsstrahlung radiation. However, there has been previously no
  strong experimental evidence for the existence of a plasma during single- or multi-bubble
  sonoluminescence."
- The measurement. In 85 wt% sulphuric acid under argon, the flash is 2,700 times as intense as in
  water under argon. The acid has very low vapor pressure, and is transparent down to 200 nm.
  Argon atom emission lines give temperatures of 8,000 ± 1,000 K at 2.3 bar, 10,700 ± 1,300 K at
  2.5 bar, and 15,200 ± 1,900 K at 2.8 bar.
- The finding. The argon excited states are about 13 eV above the ground state. They "cannot be
  thermally populated at the measured Ar emission temperatures (4,000--15,000 K)". The ionization
  energy of O$_2$ is more than twice its bond dissociation energy.
- The finding, O$_2^+$. O$_2^+$ "likewise cannot be thermally produced. We therefore conclude that
  these emitting species must originate from collisions with high-energy electrons, ions or
  particles from a hot plasma core." O$_2^+$ emission needs over 18 eV. The authors add: "to our
  knowledge, this is the first example of emission from any ion in any sonoluminescence spectrum
  under any conditions."
- Thermal conductivity. Mixtures of Ar and Ne move the temperature from about 15,000 K down to
  1,500 K. The authors write: "bubble collapse is only approximately adiabatic, and in SBSL,
  thermal conductivity of the dissolved gases is a critical experimental parameter."
- Thermal conductivity, what it bears on. Bears on the table of terms to put back. The heat that
  leaves the gas by conduction decides the temperature that the gas reaches. The conduction term
  sets the outcome at collapse.
- The shock. "The limiting emission temperature of an intense shockwave in air is only
  ~17,000 K," and shock-heated argon plasmas have line temperatures below about 20,000 K.
- The continuum. The ultraviolet continuum "may be partially blackbody radiation from the emitting
  shell surrounding an optically opaque core, and partially bremsstrahlung due to ionization. It
  could also be due to ion–electron recombination, which is likely to be present in a dense
  plasma."

What changes. I12 now has a measurement that a reader obtained and read. Species that only a plasma
can excite emit the light, and the source concludes that there is a hot plasma core. That is the
author's claim, measured. Score I12 a hit on this source. It also bears on I11: light and heat
come together, with the plasma at 15,000 K in a liquid kept at room temperature.

## Leray, Acta Mathematica 63 (1934) 193--248, in Terrell's translation, arXiv:1604.02484

The translation sets each page of the French beside its English. A reader read the English, and
looked at the French where the text layer breaks a formula. A reader checked the quotes against
the translation's TeX source on arXiv.

- Introduction I. "The theory of viscosity leads one to allow that motions of a viscous liquid are
  governed by Navier's equations. It is necessary to justify this hypothesis a posteriori by
  establishing the following existence theorem". Leray treats the equation as a hypothesis about
  the liquid. It needs a proof, and he does not take it as given. Bears on the research paper's
  thesis.
- Introduction I, a finite time. Leray expected blowup. "I have indicated a reason which makes me
  believe there are motions which become irregular in a finite time."
- Introduction I, no example. "Unfortunately I have not succeeded in creating an example of such a
  singularity."
- Introduction I, the second derivatives. "In fact it is not paradoxical to suppose that the thing
  which regularizes the motion--dissipation of energy--does not suffice to keep the second
  derivatives of the velocity components bounded and continuous."
- Introduction I, Navier's theory. Leray calls a solution that may lack the second derivatives "a
  turbulent solution". He writes: "Navier's theory assumes the second derivatives bounded and
  continuous. Oseen himself had already emphasised that this was not a natural hypothesis."
- Introduction I, a footnote that quotes Oseen. Oseen names two types of motion: regular, with no
  singularity, and irregular, with a singularity. He writes: "One is tempted from now on to
  presume that laminar motions furnished by experiment are identical to theoretical regular
  motions, and that experimental turbulent motions are identified with irregular theoretical
  motion."
- Introduction I, Oseen's question. "Does this presumption correspond with reality? Only further
  research will be able to decide."
- Introduction I, what the footnote bears on. Bears on the research paper. In the source, the
  identity of a mathematical singularity with a physical event is a presumption that research must
  test.
- Introduction I. Each turbulent solution satisfies Navier's equations except at times of
  irregularity. These times form a closed set of measure zero.
- Introduction II. The work treats unlimited liquids. Leray finds its conclusions "quite analogous"
  to those of his own paper on the plane motion of a liquid within fixed convex walls.
- Introduction II, the walls. "The absence of walls indeed introduces some complications
  concerning the unknown behavior of functions at infinity but greatly simplifies the exposition
  and brings the essential difficulties more to light."
- Introduction II, what it bears on. Bears on the entry "Never put the fluid in a box". Leray works
  with no box, and says that this brings out the essential difficulties.
- Section 10. Leray names $u_i(x,t)$ "the speed of the molecules of the liquid" ("la vitesse des
  molécules du liquide"). In the source's words, the velocity field of the equation is a velocity
  of molecules. Bears on Proposition 8 (field and molecules) and the averaged-fluid chapter.
- Chapters I and II. Strong and weak convergence in mean, and quasi-derivatives (weak
  derivatives). Then mollification, and the linearized equations, which the heat kernel and Oseen's
  tensor solve, with the energy relation (2.21). This is analysis with no physical content past the
  above.
- Section 15. "Motions of viscous liquids are governed by Navier's equations (3.1)", with $\nu$ and
  $\rho$ "constants". A solution is regular on an interval when two things hold. First, $u$, $p$
  and the derivatives in the equation are continuous. Second, continuous functions bound
  $W(t) = \int u\cdot u$ and $V(t) = \max|u|$. A regular solution has derivatives of all orders.
- Section 17, (3.4). The energy dissipation relation $\nu\int_{t_0}^t J^2\,dt + \tfrac12 W(t) =
  \tfrac12 W(t_0)$, with $J^2 = \int u_{i,k}u_{i,k}$. With (3.5) and (3.6), these are the
  "fundamental inequalities".
- Section 18, (3.7). Two regular solutions with the same initial state agree: the uniqueness of
  regular solutions. The research paper's continuation argument uses this uniqueness.
- Section 19. Existence for a regular initial state on $0 < t < \tau$, with
  $\tau = A\nu^3 V^{-2}(0)$ (3.8), by successive approximation. Leray defines the time of
  irregularity: "a solution of Navier's equations, regular in an interval $(\Theta,T)$, becomes
  irregular at time $T$ when $T$ is finite and it is impossible to extend the regular solution to
  any larger interval $(\Theta,T')$".
- Section 19, the first characterization. "Formula (3.8) reveals" it, under the heading "A first
  characterization of irregularities": "If a solution of Navier's equations becomes irregular at
  time $T$, then $V(t)$ becomes arbitrarily large as $t$ tends to $T$, and more precisely
  $V(t) > A \sqrt{\nu\over T-t}$" (3.9). A reader checked the French: the exponent is $1/2$, of
  $\nu/(T-t)$.
- Section 19, what it bears on. The research paper's continuation paragraph cites this statement as
  Leray's: a solution continues while $V$ stays bounded. Now that statement rests on a source that
  a reader read.
- Section 20. "It will be important to know whether there are solutions which become irregular."
  If they do not exist, the regular solution exists for all time. Leray proposes self-similar
  solutions $u(x,t) = [2\alpha(T-t)]^{-1/2}U[(2\alpha(T-t))^{-1/2}x]$ (3.12), which solve (3.11).
- Section 20, the system left open. Leray writes: "Unfortunately I have not made a successful study
  of system (3.11). We therefore leave in suspense the matter of knowing whether irregularities
  occur or not." The forced construction's core is self-similar, with a different, anisotropic
  scaling.
- Section 21. The second characterization: $J(t) > A\nu^{3/4}(T-t)^{-1/4}$ at an irregularity. Two
  cases of regularity: a solution never becomes irregular if $\nu^{-3}W V^2$, or $\nu^{-4}WJ^2$,
  is below a constant at some time.
- Section 22. $L^p$ forms, $p > 3$: $\int|u|^p \ge A(1-3/p)^{\ldots}\nu^{\ldots}(T-t)^{-(p-3)/2}$,
  and the matching case of regularity.
- Section 22, near rest. "The case of regularity which we are pointing out shows how a solution
  always remains regular if its initial velocity state is sufficiently near rest."
- Sections 23 to 25. Semi-regular solutions: $\int_0 V^2\,dt$ finite, and strong convergence in
  mean to the initial state. Then uniqueness and existence for three types of initial data: with
  square-summable quasi-derivatives, bounded, or in $L^p$ with $p > 3$.
- Section 26. "We have not succeeded in proving that the corresponding regular solution to
  Navier's equations is defined for all values of $t$". Leray mollifies the convective velocity
  over a length $\varepsilon$, system (5.1). "This system is very near Navier's equations when the
  length $\varepsilon$ is very short". He shows that its solution is regular for all time.
- Section 26, what it bears on. Bears on the research paper's thesis. The existence theory of the
  equation goes through a changed equation. The source calls the changed equation near Navier's
  only in the limit.
- Section 27, (5.7). The kinetic energy "remains localized at finite distance". The initial energy
  outside a smaller sphere, plus a term in $t$, bounds the energy outside a sphere.
- Sections 28 to 31. As $\varepsilon \to 0$, a subsequence converges weakly. The limit is a
  "turbulent solution". It is square-summable and divergence-free, and satisfies the weak
  equation (5.15). It also satisfies $\int_0^t \nu J^2 + \tfrac12 W(t) \le \tfrac12 W(0)$, an
  inequality and not an equality, for all $t$ outside a set of measure zero.
- Sections 28 to 31, the existence theorem. Each square-summable, divergence-free initial state has
  at least one turbulent solution for all $t > 0$.
- Section 32, footnote. "I have not been able to establish a uniqueness theorem stating that to a
  given initial state, there corresponds a unique turbulent solution." Bears on the Lienstromberg
  note: the uniqueness of Leray--Hopf solutions is still open.
- Section 33, the structure theorem. A turbulent solution is regular on open intervals. Their
  union differs from the half-line by a set of measure zero. The kinetic energy decreases on that
  set and at $t = 0$. If (3.11) had a solution that is not zero, a scaled
  $U[(2\alpha(T-t))^{-1/2}x]$ would give a turbulent solution with one irregular time.
- Section 33, what Leray gives up. "We have had to give up regularity of the solution at a set of
  times of measure zero. At these times the solution is only subject to a very weak continuity
  condition (c) and to condition (b) expressing the nonincrease of kinetic energy."
- Section 34, (6.4). All singular times come before $\nu^{-5}W^2(0)/(16A_1^4)$. Past that bound,
  "A motion which is regular up to time $\theta$ never becomes irregular". Equation (6.5) bounds
  the sum of the lengths of the irregular gaps to a power.
- Section 34, large times. For large $t$, $J(t) < A\sqrt{W(0)}(\nu t)^{-1}$ and
  $V(t) < A\sqrt{W(0)}(\nu t)^{-3/4}$. Leray adds: "I am ignoring the case in which $W(t)$
  necessarily tends to 0 as $t$ becomes indefinitely large."

What changes. The research paper said that Leray's 1934 paper "was not read for this chapter". A
reader has now read it, in Terrell's translation with the French beside it. The continuation
paragraph rests on Section 19: a solution becomes irregular at $T$ only if
$\max|u| > A\sqrt{\nu/(T-t)}$. The research paper now cites the paper as read, in
`theory/theory/millennium/chapters/chapter_discarded_terms.tex`.

Three of Leray's sentences bear on the thesis, and belong in the research paper with a citation.
First, the equation as a hypothesis, which needs a proof a posteriori. Second, Oseen's presumption
that experimental turbulence is mathematical irregularity, which "only further research will be
able to decide". Third, the absence of walls as what "brings the essential difficulties more to
light". The last bears directly on the entry "Never put the fluid in a box".

## Ladyzhenskaya, Trudy Mat. Inst. Steklov. 102 (1967) 85--104

*О новых уравнениях для описания движений вязких несжимаемых жидкостей и разрешимости в целом
для них краевых задач* (On new equations for describing the motions of viscous incompressible
fluids and the solvability in the large of their boundary value problems), from the MathNet.ru
scan `tm2939`. The text layer of the scan is unreadable. A reader drew its 20 pages as images and
read them in the Russian. The quotes are the notes' translation.

- Opening. "In my report at the Congress of Mathematicians of 1966 I proposed to describe the
  motions of viscous incompressible fluids by one of the following systems".
- Opening, the systems. System (0.1) has the stress $(\nu_0 + \nu_1 v_x^2)v_{x_k}$. In (0.2),
  $\nu_0 + \nu_1\,\mathrm{rot}^2v$ acts on $\mathrm{rot}\,v$. System (0.3) has
  $\nu(v_x) = \nu_0 + \nu_1\int_\Omega v_x^2\,dx$, a viscosity that the total rate of deformation
  of the whole flow sets. Here $\nu_0, \nu_1 > 0$. System (0.4) uses the symmetric deformation
  tensor, and "has the advantage over (0.1) that the deformation tensor in it is symmetric."
- Opening, what the paper does. The paper proves, and does not argue that any fluid obeys these
  laws.
- Opening, no physical argument. "I shall not discuss here the arguments of a physical character in favour of these
  systems, but shall prove that the boundary value problems for them are uniquely solvable 'in the
  large' and stable over any finite interval of time."
- §1, (1.1). $A(v_x) = \nu_0 + \nu_1|v_x|^{2\mu}$, in a domain $\Omega \times [0,T]$ with $v = 0$ on
  the boundary; "for inessential simplifications we shall take $\Omega$ to be a bounded domain".
  In the notation of Lienstromberg, Schiffer and Schubert this is $p - 2 = 2\mu$.
- Energy estimates (1.3) and (1.4), and a third (1.5) from a product with $v_t$. For
  $\mu \ge 1/5$, Sobolev's embedding bounds the convective term (1.6), and Gronwall's lemma
  (Lemma 1.1) closes (1.17).
- Galerkin approximations. The limit in the nonlinear viscous term comes from "the idea of Minty
  and Browder" on monotone operators. Their inequality (1.27) is
  $[A^k(v'_x) - A^k(v''_x)]\,(v'_{x_k} - v''_{x_k}) \ge \nu_0(v' - v'')^2_x$.
- Theorem 1.1. If $\mu \ge 1/5$, problem (1.1) has at least one generalized solution for every
  $f \in L_2(Q_T)$ and initial value in the right space. Theorem 1.2: at most one, if
  $\mu \ge 1/4$. In the exponent $p$, existence for $p \ge 12/5$ and uniqueness for $p \ge 5/2$.
- Theorem 1.3. The same for (0.2). Theorem 1.4. With $\int_0^\infty\|f\|\,dt < \infty$, solutions
  exist on the whole half-line.
- §2, Theorem 2.1. In system (0.3), $\nu$ depends on $\int v_x^2$. The system has a unique
  solution in a class with $\max\|v\| + \|v_{tx}\|$ finite. Theorem 2.3: if $f$ and $S$ are
  smooth, the solution is classical. A change of time variable $\tau = \int_0^t\varphi(\xi)\,d\xi$
  turns it into the Navier--Stokes system, with a new scale that changes in time (2.16).
- §3, stability. "Solutions found in §§1 and 2 are stable on any finite interval of time. If the
  forces $f(x,t)$ decay with time fast enough, the solutions tend to zero as $t \to \infty$" (3.4).
  Solutions with nearby forces and initial data attract each other when $\nu_0$ exceeds a bound
  set by the solution (3.8).
- §4, stationary problems. They are solvable in an arbitrary domain for arbitrary $f$. This holds
  for the flow past a body with a constant velocity at infinity (4.18), (4.19).
- §4, the flux condition. "For the Navier--Stokes equations the
  solvability of stationary boundary problems was proved under the condition that the flux of the
  vector $a$ through each closed boundary surface is zero. For the problems considered here this
  assumption is removed."
- References include Ladyzhenskaya's *Mathematical questions of the dynamics of a viscous
  incompressible fluid* (1961), Minty (1962, 1963), Browder (1965), Leray and Lions (1965).

What changes. When a reader wrote this note, the research paper said that nobody read
Ladyzhenskaya's papers for it. A reader then read the first of the three that Lienstromberg, Schiffer
and Schubert cite. The sections below read the other two, and the research paper now cites all
three.

The paper bears on the section on a kept magnitude in two ways. First, Ladyzhenskaya put a
viscosity that grows with the rate of deformation in place of the constant one. She proved
existence, uniqueness and stability in the large for every time. For equation (1) this is open.
Second, she wrote that she would not argue for the systems on physical grounds. The proved
regularity comes from a stress law that she chose, and nobody measured.

## Ladyzhenskaya, *The Mathematical Theory of Viscous Incompressible Flow*, second English edition

Gordon and Breach, translated by Richard A. Silverman and John Chu. The preface is dated Leningrad,
autumn 1968, and the file is a later printing. It is a scan with no text layer. A reader drew it as
images, four pages to a sheet, and read it. This is the third of the sources that Lienstromberg,
Schiffer and Schubert cite.

- Dedication: to her father, to V. I. Smirnov, "and Jean Leray".
- Preface to the second English edition. "The basic problem of the unique solvability in the large
  of the general three-dimensional nonstationary problem is still open."
- Preface to the second English edition, the two cases. "Up to the present time, essentially only
  two cases of unique solvability of the general nonstationary problem have been proved". The
  first is for any time, but only for small Reynolds numbers and potential forces. The second is
  for any data, but only for a small time.
- Preface to the second English edition, the supplement. "In a supplement, I propose alternate
  fundamental equations for fluid mechanics, whose mathematical character is advantageous relative
  to the Navier--Stokes equations, and which appear to me to be potentially useful in describing
  viscous fluid flows. For these equations, the initial-boundary-value problems are uniquely
  solvable in the large."
- Preface to the first English edition. Take flow with sources in an unbounded plane domain. There
  the problem "can have infinitely many solutions". She gives the family $u_r = c/r$,
  $u_\phi = c_1(1/r - r^{(c/\nu)+1})$ for $c < -2\nu$.
- Introduction, two questions. The first: do the equations have a unique solution? The second:
  "how satisfactory is the description of real flows given by the solutions of these equations?"
- Introduction, the scapegoat. The Navier--Stokes model "had to serve as a scapegoat, answering for
  all the accumulated absurdities of the theory of ideal fluids".
- Introduction, two paradoxes. Poiseuille flow is the only symmetric solution in a pipe for every
  Reynolds number, and Couette flow is the same. But experiments show them only below a critical
  value.
- Introduction, the observed flows. "In both cases, it is not known whether the Navier--Stokes
  equations have solutions for large $R$ which correspond to the observed flows."
- Introduction, footnote. "The inadequacy of this explanation of the paradoxes cited above may be
  seen by noting that the size of the critical value of $R$ depends on the conditions of the
  experiment, and can be considerably increased by performing the experiment very carefully."
- Introduction, a large force. "If a large force $f$ acts on the fluid for an extended interval of
  time, then the quantities $D^m_x v_k$ ... can become so large that the assumption that they are
  comparatively small, made in deriving the Navier--Stokes equations from the statistical
  Maxwell--Boltzmann equations, will no longer be satisfied, just as other assumptions of the
  Stokes theory, i.e. the assumption that the kinematic viscosity and the thermal regime are
  constant, will be far from valid."
- Introduction, the transition. "Because of this, it is hardly possible to explain the transition
  from laminar to turbulent flows within the framework of the classical Navier--Stokes theory."
- Introduction, what it bears on. Bears directly on the research paper's thesis and on the forced
  construction. Ladyzhenskaya names the constant viscosity and the constant thermal regime as
  assumptions that fail when a large force acts for a long time. That is the situation of the
  forced construction.
- Introduction, three problems. "We call the reader's attention to the following three problems".
  The first is unique solvability in the large in three dimensions. The second is stationary
  problems in multiply connected regions. The third is whether solutions go to those of an ideal
  fluid as $\nu \to 0$.
- Chapter 1. Function spaces, and Lemmas 1 to 3, which are Ladyzhenskaya's inequalities. Among them
  is $\int u^4 \le 4(\int u^2)^{1/2}(\int|\nabla u|^2)^{3/2}$ in three dimensions. The constants
  do not depend on the size of the domain. §2: $L_2(\Omega) = G(\Omega) \oplus \mathring J(\Omega)$,
  gradients and solenoidal fields. §3: Riesz and the Leray--Schauder principle.
- Chapter 2, opening. "In all cases considered here, the only important assumption is that a
  system of coordinates can be chosen in which the domain $\Omega$ filled by the fluid does not
  change".
- Chapter 2, opening, density and viscosity. "we set the density of the fluid equal to 1, and we
  assume that the kinematic viscosity $\nu$ is constant." The wall condition is "the adhesion
  condition".
- Chapter 2, §§1 to 4. The linear Stokes problem, with generalized solutions by Riesz's theorem.
  They are unique, and have second derivatives where $f$ allows. Then exterior problems, and plane
  flows with the Stokes paradox. In that paradox, no solution of the plane problem past an obstacle
  is zero at the body and goes to a given velocity at infinity. In a bounded domain, the operator
  $\tilde\Delta$ is self-adjoint and negative-definite, with a discrete spectrum.
- Chapter 2, §5, "The Positivity of the Pressure". The system "determines the pressure $p(x)$ to
  within an arbitrary additive constant." The pressure need not be bounded or of one sign. For
  $f \in L_2$, $p + \mathrm{const}$ "will in fact neither be bounded in absolute value nor have
  constant sign".
- Chapter 2, §5, the requirement. "It is reasonable to relinquish the requirement that $p(x)$ (or,
  more exactly, $p(x) + \mathrm{const}$) be positive at every point; instead, we replace the
  physical requirement that the pressure be non-negative by the requirement that the integrals
  $\int_\Sigma |p|\,dS$ be bounded over two-dimensional surfaces $\Sigma$."
- Chapter 2, §5, the meaning. "Actually, the integrals $\int_\Sigma p\,dS$ only have physical
  meaning for areas $\Sigma$ whose sizes are not less than a certain positive number (stipulated by
  the limits of accuracy of measurement and by the discreteness of the liquid medium)."
- Chapter 2, §5, what it bears on. Bears on Proposition 13 (the pressure has no level) and on the
  averaged-fluid chapter. The source says that the pressure of the equation has a meaning only as
  an average over an area. The area must be above a size that measurement and the molecules set.
- Chapter 3. Hydrodynamical potentials (Odqvist, Lichtenstein). The fundamental solution of the
  Stokes system by the Fourier transform. Volume and layer potentials, integral equations, Green's
  function, and estimates in $W^2_2$.
- Chapter 4. The linear nonstationary problem: generalized solutions, uniqueness, the energy
  inequality, smoothness, and the behavior as $t \to \infty$. Theorem 7 gives decay in a bounded
  domain when $\int\|f\|$ converges. Then Fourier series, and the limit of zero viscosity for the
  linear problem (Theorem 9). Last, the Cauchy problem (Theorem 10).
- Chapter 4, §2, (27). The Green's tensor of the linear Cauchy problem has the pressure
  $p^k(x,t) = -\partial_{x_k}(1/4\pi|x|)\,\delta(t)$. This pressure comes at the instant of the
  force, and goes to all of space at once. Bears on Proposition 12 of the research paper: the
  source writes down the instantaneous pressure.
- Chapter 5, opening. Stationary problems "have at least one laminar solution for arbitrary
  Reynolds numbers" when the flux through each part of the boundary is zero. Lichtenstein and
  Odqvist give uniqueness "In the small" for bounded domains, and Leray and Finn for unbounded
  domains. The method is Riesz's theorem and the Leray--Schauder principle. Theorem 1 of §1 is for
  bounded domains with zero boundary data.
- Chapter 5, §§1 to 6. A generalized solution exists for any force (Theorem 1). It is unique only
  when $2\sqrt3\,\mu_1^{-1/4}\nu^{-2}|f| < 1$, a small Reynolds number (Theorem 2). Then unbounded
  domains (Theorem 3). Then boundary data that are not zero, with zero flux through each part of
  the boundary (Theorem 4). Then flow past obstacles (Theorem 5).
- Chapter 5, smoothness. The smoothness of the generalized solutions has "the same local character
  as for Laplace's operator" (Theorems 6, 7). Theorem 8 gives uniform convergence to the velocity
  at infinity. When only the total flux is zero, "It is not clear whether the nonlinear boundary
  value problem is solvable 'in the large'".
- Chapter 6, §1. "If all the data of the problem are independent of one of the coordinates ...
  then the problem has a unique solution 'in the large', i.e. at all instants of time, with no
  restrictions whatsoever on the smallness of $f$, $a$ or the domain. The same is true in the
  three-dimensional problem if there is axial symmetry and the axis of symmetry does not belong to
  the domain occupied by the fluid. In the general three-dimensional case, it has been shown that
  the problem has a unique solution for all $t \ge 0$ under the condition that the forces $f$ are
  derivable from a potential and that the 'generalized Reynolds number' is less than 1 at the
  initial instant of time. However, if these conditions are not met, then it has been proved only
  that the problem has a unique solution for a certain time interval."
- Chapter 6, §1, Hopf. Hopf's weak solutions exist for all time, "but Hopf did not give the proof
  of uniqueness of these solutions and thereby did not justify such extension of the notion of
  solution."
- Chapter 6, §1, what "proved" means. The statement "it has been proved that the problem has a
  unique solution" "can have very different meanings depending on the function space in which one
  looks for the solution". Also: "for every problem there are infinitely many 'generalized
  solutions', but they coincide with the classical solution, if the latter exists."
- Chapter 6, §1, what it bears on. Bears on the workbook's status table: what "proved" means
  depends on the space that the claim names.
- Chapter 6, §1, Theorem 1. At most one generalized solution in her class, with $\int v^4\,dx$
  bounded. §2, Lemmas 1 to 6, give a priori estimates. Lemma 3 bounds solutions when the initial
  data and the forces are small against $\nu^3/\beta^2$. For large data, Lemma 4 gives a time
  $T_1$ that the data set. Lemma 5 gives estimates for all time in plane flows. Lemma 6 does the
  same for axially symmetric flows whose axis is outside the domain.
- Chapter 6, §3, Theorems 2 to 6. Existence by Galerkin. Plane flows have it for all $t \ge 0$
  (Theorem 2). Potential forces with small initial data have it for all $t$ (Theorem 3, condition
  (42) $\|v_x(x,0)\|\cdot\|v_t(x,0)\| < \nu^3/\beta^2$). General data have it on an interval
  $0 \le t \le T_1$ (Theorem 5). Axial symmetry, with the domain at a positive distance $\delta$
  from the axis, has it for all $t$ (Theorem 6).
- Chapter 6, §3, what it bears on. Bears on the forced construction. Her axisymmetric theorem needs
  the axis kept out of the fluid. The core of the forced construction sits on the axis.
- Chapter 6, §§4 to 6. Generalized solutions are classical when $f$ is Hölder (Theorem 7).
  Golovkin and Solonnikov give sharper results (Theorems 8, 9). Plane flows are stable (Theorems 10
  to 12). Hopf's weak solutions exist for all time (Theorem 13).
- Chapter 6, a footnote on uniqueness. "We have constructed an example of nonuniqueness in this
  class of weak solutions for the Navier--Stokes equations for the boundary conditions when on the
  boundary two components of $v$ and one component of $\mathrm{curl} \,v$ are fixed". The footnote
  "shows that the description of the class of uniqueness ... is precise". Theorem 15 gives
  uniqueness among weak solutions in $L_{q,r}$ with $1/r + n/2q \le 1/2$, the
  Serrin--Prodi--Ladyzhenskaya class.
- Chapter 6, §7. The limit of zero viscosity is solved for plane flows. But "for the
  initial-boundary-value problem (1), the question is open even for plane flows."
- Chapter 6, §8, Theorem 18. Take the Cauchy problem on all of space, for all $t \ge 0$, and any
  force in $L_{5/4} \cap L_2$. It has at least one weak solution with $v_t, v_{x_ix_j}, p_x$ in
  $L_{5/4}$, "no restrictions concerning the smallness of $f$". The theorem does not claim
  uniqueness.
- Supplement, "New Equations for the Description of the Motion of Viscous Incompressible Fluids".
  Three systems, (1) to (3). The first has the viscosity $\nu(v_x) = \nu_0 + \nu_1\int v_x^2$. The
  second has a stress $T_{ik}$ with $|T| \le c(1 + |\hat v|^{2\mu})|\hat v|$, $\mu \ge 1/4$. The
  third is its special case $(\nu_2 + \nu_3|\hat v|^2)v_{ik}$. "Many advantages suggest the use of
  one of the following systems."
- Supplement, the general law. "The motion of continuous media is described by"
  $\rho\,dv/dt = \mathrm{div}\,T + \rho f$. Stokes's postulates give $T = -pE + \beta D + \gamma
  D^2$. She cites Serrin, Handbuch der Physik VIII/1.
- Supplement, statistics. "The analysis of Maxwell--Boltzmann statistical equations yields further
  indications about the form and properties of the $T_{ik}$ functions and corroborates that the
  conditions (1)--(3) for many collision models are natural."
- Supplement, the theorems. Theorem 1 gives unique generalized solutions for any data. They are
  classical when $f$ is Hölder and $S$ is smooth. Theorem 2 gives a unique, stable solution on any
  finite interval. Stationary problems are solvable "in the large". They need zero flux across the
  whole boundary only, not across each part of it.
- Supplement, the difference from chapter 6. "The proofs largely repeat the arguments used in
  chapter 6. But there is one essential difference in them which is connected with the nonlinear
  principal parts". The energy norm of the new system is stronger than that of Navier--Stokes.
  Thus the quantity $T$ in (11) "is arbitrary, and need not be small".
- Comments, chapter 5. Leray's 1933 a priori estimates "essentially solved the problem of the
  existence of laminar flows for any Reynolds number". But Leray "did not state this explicitly in
  his later publications".
- Comments, chapter 5, the belief. "it was thought until very recently (at least in the USSR) that
  the problem of the existence of laminar flows for any Reynolds number was still open". And
  "[m]any of the hydrodynamicists and mathematicians concerned with this problem were convinced
  that laminar flows did not exist for arbitrary Reynolds numbers. This conviction was based on
  numerous experiments, which always showed that the flow was turbulent for large Reynolds
  numbers."
- Comments, chapter 5, the cause. "However, it follows from the results of chapter 5 that the cause
  of this effect is not that the solution does not exist, but ... that it is unstable, and possibly
  non-unique."
- Comments, chapter 5, what it bears on. Bears on the research paper's thesis and on transitivity
  (I9). The flow that experiments show is the stable solution of the equation, one of several that
  it has.
- Additional comments. "As before, this problem remains open": the unique solvability in the large
  of the general nonstationary problem. Yudovich proved that periodic solutions exist for periodic
  forces. Prodi and Lions defined weak solutions with $\int v^4$ bounded in three dimensions. Finn
  proved unique stationary flow past a body for small data.
- Additional comments, zero viscosity. For the limit as the viscosity $\nu$ goes to zero: "one does
  not find any ... mathematical solution even for two-dimensional problems if boundaries are
  present."
- Additional comments, references. There are 132 of them. They include Leray's three papers of
  1933--1934, Hopf (1950--51), Odqvist (1930) and Serrin's Handbuch article (1963).
- Comments, chapter 4. The works of Dolidze on the nonstationary problem "are ... in error". They
  take the linear operator to behave as the heat operator.

What changes. The research paper's sentence that "Ladyzhenskaya's papers were not read for this
chapter" no longer holds. A reader read the 1967 Trudy paper, the 1968 LOMI paper on
modifications, and the book. A reader also read the 1968 LOMI paper on axial symmetry.

There are three findings for the research paper. First, the book's introduction states the thesis
of the chapter on dropped terms in its own words. When a large force acts for a long time, the
derivatives grow until the assumptions of the Maxwell--Boltzmann derivation fail, "just as other
assumptions of the Stokes theory, i.e. the assumption that the kinematic viscosity and the thermal
regime are constant, will be far from valid."

Second, the 1968 modifications paper derives the viscosity that regularizes the equation from the
dropped temperature coupling. That is Propositions 3 and 4 run forward to a regular equation.
Third, §5 of the book's chapter 2 holds that the pressure has a physical meaning only as an average
over an area. The area must be above a size that measurement and the discreteness of the liquid
set. This belongs beside Proposition 13 and the averaged-fluid chapter.

## Ladyzhenskaya, Zap. Nauchn. Sem. LOMI 7 (1968) 126--154

*О модификациях уравнений Навье--Стокса для больших градиентов скоростей* (On modifications of
the Navier--Stokes equations for large gradients of the velocities), MathNet.ru `znsl2239`. A
reader read it in the Russian, from page images two pages to a sheet, 29 pages. The quotes are the
notes' translation. This is the second of the three papers that Lienstromberg, Schiffer and
Schubert cite for the energy equality at large exponents.

- Opening. "In this article I continue the discussion of replacing the Navier--Stokes equations by
  others, somewhat more complicated, but having definite advantages".
- Opening, her reports. She refers to her reports at the 1966 Congress and at the 1968 All-Union
  Congress of Mechanics in Moscow.
- (1) to (3). A continuous medium obeys $\rho\,dv/dt = \mathrm{div}\,\mathcal{P} + \rho f$.
- (1) to (3), the stress. "If one accepts Stokes's postulates on the character of the dependence of $\mathcal{P}$ on the tensor of
  rates of deformation $\mathcal{D}$", the stress is $\mathcal{P} = \alpha E + \beta\mathcal{D} +
  \gamma\mathcal{D}^2$. Here $\alpha, \beta, \gamma$ are scalar functions of the invariants.
- (1) to (3), the incompressible fluid. For an incompressible fluid,
  $\mathcal{P} = -pE + \beta(\hat v^2, \det\mathcal{D})\mathcal{D} + \gamma
  (\hat v^2, \det\mathcal{D})\mathcal{D}^2$.
- (1) to (3), the pressure. The function $p$ "is most often called the pressure (by the analogy by
  which this pressure is connected with the pressure given by measuring instruments)." Bears on
  Proposition 13. The paper calls the pressure of the incompressible equations a pressure by
  analogy with the measured one.
- Conditions 1) to 3) on the stress $T_{ik}$. These are continuity, growth
  $|T| \le c(1 + |\hat v|^{2\mu})|\hat v|$ with $\mu \ge 1/4$, coercivity, and monotonicity (3).
  Example (5) is $T_{ik} = \beta(\hat v^2)v_{ik}$, with a "viscosity coefficient" $\beta(\tau)$.
  It is positive and increases, and for large $\tau$ it lies between $C_1\tau^\mu$ and
  $C_2\tau^\mu$.
- The physical argument, (6) to (12). "Existing derivations of the equations of motion from the
  statistical Boltzmann equation give some indications for the choice of the function $\beta(\tau)$
  for different models of collisions of gas molecules."
- The physical argument, the system. For the velocity and the temperature $T$, these derivations
  give the system (6), (7): $v_t + v_kv_{x_k} - \partial_{x_k}(\mu v_{ik}) = -p_{x_i} + f_i$ and
  $T_t + v_kT_{x_k} - \partial_{x_k}(\kappa T_{x_k}) - c\mu\hat v^2 = 0$.
- The physical argument, the coefficients. Here $\mu$ and $\kappa$ are "the coefficients of
  viscosity and heat conduction, which depend in a definite way on $T$ (the form of this dependence
  is determined by the model of interaction between the molecules)". The paper adds: "in most cases
  they increase monotonically as $T \to \infty$".
- The physical argument, the inequalities. With $\theta(T) = \int dT/\mu(T)$, (8) is
  $\theta_t + v_k\theta_{x_k} - c_1\mu\Delta\theta - 2c_1\mu'\mu\theta_x^2 - c\hat v^2 = 0$. On
  all of space, (9) is $\min\theta(x,0) + ct_1\min\hat v^2 \le \theta(x,t_1) \le
  \max\theta(x,0) + ct_1\max\hat v^2$. In a bounded domain, (10) holds with the boundary values.
- The physical argument, the form of $\theta$. "These strictly derived inequalities give some
  ground to accept that the dependence of $\theta$ on $\hat v^2$ has the form" (11)
  $\theta = \nu_1(1 + \varepsilon\hat v^2)$, $\varepsilon \ll 1$.
- The physical argument, the tensor. For hard spheres and the quasi-Maxwellian model,
  $\mu(T) = c_2\sqrt T$, and $\mu = \tfrac{c_2^2}{2}\theta = \nu_0(1 + \varepsilon\hat v^2)$. "Thus
  in these cases it seems natural to take the tensor $T_{ik}$ in the form" (12)
  $T_{ik} = \nu_0(1 + \varepsilon\hat v^2)v_{ik}$.
- After (12). This tensor is "the simplest among all possible dependences (2) of $\mathcal{P}$ on
  $\mathcal{D}$ (if one does not count the linear dependence of $\mathcal{P}$ on $\mathcal{D}$
  leading to the Navier--Stokes equations) for which the dissipation function $\Phi =
  (\beta\mathcal{D}:\mathcal{D} + \gamma\mathcal{D}^2:\mathcal{D}) > 0$".
- After (12), the regularizer. The system (13) "differs from the Navier--Stokes system only by the
  term containing the small $\varepsilon$. For it, unlike the Navier--Stokes system, one succeeds
  in proving unique solvability of initial-boundary problems (and solvability of stationary
  boundary problems) for any Reynolds numbers. The term containing $\varepsilon$ can be regarded as
  a kind of 'regularizer' of the Navier--Stokes system, 'correcting' it when $|\hat v|$ becomes
  very large."
- After (12), a footnote. "One may even take in (12) $\varepsilon = \varepsilon_1 t$,
  $\varepsilon_1 = \mathrm{const} > 0$."
- Other molecular models. A molecular repulsion as $1/r^\nu$ with $\nu = 12$ gives
  $\mu = c_3T^\lambda$, with $\lambda = \tfrac12 + \tfrac{2}{11} = \tfrac{15}{22}$. With (11), it
  gives a tensor that meets conditions 1) to 3). "Other models known to me, together with (11),
  also lead to tensors $T$ satisfying conditions 1)--3)."
- §1, Theorem I. Take conditions 1) to 3), initial data in $\mathring J(\Omega)$, and
  $f \in L_{2,1}(Q_T)$. Then problem (4), (17) has a unique generalized solution, continuous in
  time in $L_2$. The theorem holds for a bounded and for an unbounded domain $\Omega$. The proof is
  by Galerkin and monotonicity, as in the 1967 paper.
- §1, end. Take $f = f(x)$ in a bounded domain. Then
  $\|v(x,t)\| \le \|v(x,0)\|e^{-\nu t/c_\Omega} + \tfrac{c_\Omega}{\nu}\|f\|(1 - e^{-\nu t/c_\Omega})$,
  "true for $\varepsilon \ge 0$ and $\mu \ge 0$, i.e. also for the Navier--Stokes equations".
- §2, Theorem 2.1. Stationary problems are solvable in bounded and unbounded domains with any
  positive $\nu, \varepsilon, \mu$.
- References. Serrin, *Mathematical foundations of classical fluid mechanics* (1963). Chapman and
  Cowling, *The mathematical theory of non-uniform gases* (1960). Huang, *Statistical mechanics*
  (1966). Uhlenbeck and Ford, *Lectures in statistical mechanics* (1965).

What changes. The research paper's thesis did not have this source until now. Ladyzhenskaya
derives her modified viscosity from the coupling that equation (1) drops, in three steps. First,
kinetic theory makes the viscosity rise with the temperature, $\mu = c_2\sqrt T$ for hard spheres.
Second, the energy balance (7), with the shear heat $c\mu\hat v^2$, makes the temperature rise with
the rate of deformation, which the paper proves as (9) on all of space. Third, the two together give
$\mu = \nu_0(1 + \varepsilon\hat v^2)$, a viscosity that grows with $|D|^2$.

With that term kept, she proves unique solvability for every Reynolds number. For equation (1),
that is open. The research paper's Propositions 3 and 4, the dropped term $2\mu'(T)D\nabla T$ and
the energy balance, make one argument in this source with its section on a kept magnitude. Put the
temperature back, and the equation is regular.

Two cautions stand beside it. For a gas, $\mu$ rises with $T$. For water it falls, with
$(\ln\mu)' = -0.0245$ per kelvin at 20 °C (IAPWS R12-08). Her derivation then gives the opposite
sign of $\varepsilon$, where her theorem does not apply. Also, she says that the inequalities give
"some ground" for (11). She does not claim a derivation of it.

## Ladyzhenskaya, Zap. Nauchn. Sem. LOMI 7 (1968) 155--177

*Об однозначной разрешимости в целом трёхмерной задачи Коши для уравнений Навье--Стокса при
наличии осевой симметрии* (On the unique solvability in the large of the three-dimensional Cauchy
problem for the Navier--Stokes equations in the presence of axial symmetry), MathNet.ru
`znsl2240`. A reader read it in the Russian, from page images, 23 pages. The quotes are the notes'
translation. This is not the paper of the same volume that Lienstromberg, Schiffer and Schubert
cite. That paper, *Modifications of the Navier--Stokes equations for large gradients of the
velocities*, pages 126--154, has its own section above.

- Opening. At the 1966 Moscow Congress, she announced unique solvability in the large of two
  problems for Navier--Stokes: the Cauchy problem and one initial-boundary problem. This holds "in
  the case of axial symmetry (in the narrow sense)". She also gave the relation (17), from which the
  new a priori estimates follow.
- Opening, the narrow sense. The initial velocity and the force do not depend on the angle, and
  have no swirl: $v_0^\varphi = f^\varphi = 0$.
- (1) to (5). Cylindrical equations, with $\omega = v^r_z - v^z_r$ "the only nonzero angular
  component of the vorticity". A stream function $\psi$ gives $v^r = \psi_z/r$ and
  $v^z = -\psi_r/r$. She poses the problem on
  $\Pi_{\varepsilon R} = \{\varepsilon \le r \le R, |z| \le R\}$, and then lets
  $\varepsilon \to 0$ and $R \to \infty$.
- (13). The energy relation.
- (17), (18). A product with $\Phi(\omega/r)$ gives
  $\tfrac12\frac{d}{dt}\int(\omega/r)^2 r\,dr\,dz + \nu\int(\nabla(\omega/r))^2 r\,dr\,dz = \int
  \mathcal{F}\,\omega/r\,dr\,dz$. The flow carries and diffuses the quantity $\omega/r$, and its
  equation has no term that stretches it. The new estimates (23) to (25) make the problem solvable
  in the large.
- Theorem 1. The problem in $\Pi_{\varepsilon R}$ is uniquely solvable, with bounds that do not
  depend on $\varepsilon$ and $R$. Theorem 2: under (45), (46), the Cauchy problem on all of space
  is uniquely solvable for every $T$. Theorem 3: with Hölder forces, the solution is classical.
- Closing. With (22), the estimates (23), (24) do not depend on $\nu$. A choice of
  $\Phi = r^{2k-1}$ with $k \to \infty$ bounds $\max|\omega/r|$ independently of $\nu$. This opens
  the limit $\nu \to 0$ to the Euler equations.

What it bears on. With no swirl, the axisymmetric Navier--Stokes problem is regular for all time,
on all of space, with no box. The forced construction is axisymmetric with swirl, $u_\theta$, and
the swirl carries its blowup. The swirl is what this theorem excludes. Bears on I7 and I8: the
turn removes the guarantee.

## Heaviside step function, Wikipedia

The article at en.wikipedia.org/wiki/Heaviside_step_function, read through. It is a tertiary
source. It states the definitions, and names Heaviside's operational calculus as the origin. It is
not Heaviside's own text, which is still not obtained.

- Definition. $H(x) = 1$ for $x \ge 0$ and $0$ for $x < 0$; the value at zero is a convention, $1$
  (right-continuous), $0$ (left-continuous) or $\tfrac12$ (so that $H(x) = \tfrac12(1 + \mathrm{sgn}
  \,x)$). In optimization $H(0)$ may be the whole interval $[0,1]$.
- The Dirac delta is the weak derivative of $H$, $\delta = dH/dx$; $H$ is the integral of $\delta$.
- Smooth approximations: $\tfrac12 + \tfrac12\tanh kx = 1/(1 + e^{-2kx})$; $\tfrac12 +
  \tfrac1\pi\arctan kx$; $\tfrac12 + \tfrac12\mathrm{erf}\,kx$; each tends to $H$ as $k \to \infty$.
- Heaviside used it in operational calculus "to represent switching phenomena", in telegraphic
  communications.

What it bears on.

1. The box. A box is a product of step functions, $\prod_i H(x_i)H(1 - x_i)$. A box multiplies the
   fluid by an indicator, and the derivative of the indicator is a delta on the walls.
   Proposition 6's loss is the transform of that product: the step sits at the walls.
2. The forced construction's cutoffs. Each cutoff $\chi_X$, $\chi_t$, $\chi(c_nq)$ of Sections 3.5,
   5 and 10 is a smooth step: one inside, zero outside, and smooth between. The force is the
   residual of fields times smooth steps. Its support is where the steps switch.
3. The pressure at an instant. Ladyzhenskaya's Green's tensor (book, chapter 4, (27)) has the
   pressure $p^k = -\partial_{x_k}(1/4\pi|x|)\,\delta(t)$. Let a force switch on as a step in
   time. Its pressure is then a delta in time over all of space. That is Proposition 12 in
   Heaviside's terms.
4. Fluid tension and switching. The analytic approximations make a step from a steepness $k$.
   Read a cavitation threshold as a step in pressure. Then it is the $k \to \infty$ limit of a
   smooth transition. The continuum equation does not carry the width of that transition.

## Ożański and Pooley, arXiv:1708.09787v1, a modern review of Leray's paper

Kept as a guide to Leray's paper, and read at its abstract, introduction and Section 1.

- Introduction. Leray studied the equations on the whole space $\mathbb{R}^3$ with explicit kernels;
  later authors adopted Faedo--Galerkin methods. Hopf (1951) treated bounded domains;
  Ladyzhenskaya (1959) proved global existence and uniqueness of strong solutions in bounded
  two-dimensional domains. Serrin, Prodi and Ladyzhenskaya (1967) gave the $L^r_tL^s_x$ condition
  $2/r + 3/s \le 1$; the endpoint $s = 3$ is Escauriaza, Seregin and Šverák (2003). Scheffer (1977)
  and Caffarelli, Kohn and Nirenberg (1982): the one-dimensional Hausdorff measure of the singular
  set is zero.
- Introduction, the set of singular times. Its upper box-counting dimension is at most $1/2$.
- Introduction, weak solutions. Weak solutions "can be thought of as weak continuations of the
  strong solution beyond the blow-up time, a revolutionary idea at the time."
- Section 1.1. The change of scale $u_\nu(x,t) = \nu u(x, \nu t)$, $p_\nu = \nu^2 p(x, \nu t)$
  takes a solution at viscosity one to one at viscosity $\nu$. It differs from the forced
  construction's (10.22), which fixes time and scales space. Both remove $\nu$, and neither changes
  the form of the equation.

## Navier, Mémoires de l'Académie royale des sciences 6 (1827) 389--440

*Mémoire sur les lois du mouvement des fluides*, read 18 March 1822. A reader read it in the French,
from the checked Wikisource text of the volume (djvu pages 577 to 628), with its formulas in TeX.
The quotes are the notes' translation.

- §I, opening. The equations of the geometers "suppose that the molecules of the fluid can take any
  motions whatever relative to one another without opposing any resistance, and slide without
  effort on the walls of the vessels in which the fluid is contained."
- §I, new notions. "But the considerable, or total, differences that some natural effects present
  with the results of the known theories show the necessity of having recourse to new notions, and
  of taking account of certain molecular actions which show themselves principally in the phenomena
  of motion."
- §I, pipes. Water through a long pipe of small diameter flows far slower than the calculation
  gives, "and subject to different laws".
- §I, the fluid. "We represent this body as an assemblage of material points, or molecules, placed
  at very small distances from one another."
- §I, the volume. In repose, repulsion and pressure set the distances of the molecules, "which has
  determined the size of the volume occupied by the body, by reason of the temperature and the
  exterior pressure". Navier's fluid is molecules, and the temperature and the pressure set its
  volume. Bears on Proposition 8 and on the density rows.
- §I, the principle. "In a fluid in motion, two molecules that approach one another repel more
  strongly, and two molecules that separate repel less strongly, than they would if their present
  distance did not change; and we take for principle that by the effect of the motion of a fluid,
  the repulsive actions of the molecules are increased or diminished by a quantity proportional to
  the speed with which the molecules approach or separate."
- §I, what the principle bears on. Navier takes linear friction as a principle. Bears on the open
  entry "Friction is not linear, anywhere". The linearity is the point that Navier starts from, and
  not a result.
- §II. The repulsive force between two molecules is $f(\rho)$. It decreases "very rapidly" with the
  distance $\rho$. Its sum over a sphere about a molecule gives the pressure
  $p = \tfrac{4\pi}{3}\int_0^\infty \rho^3 f(\rho)\,d\rho$, "and which measures the resistance
  opposed to the pressure". The continuum pressure is a sum of molecular forces.
- §III. With $F(\rho)$ the motional part,
  $\varepsilon = \tfrac{8\pi}{30}\int_0^\infty \rho^4F(\rho)\,d\rho$. A volume integral takes the
  place of the sum over all molecules, "since all the points in an infinitely small rectangular
  element" have values that differ by an infinitely small amount.
- §III, the equations. $P - dp/dx = \rho(du/dt + u\,du/dx + v\,du/dy + w\,du/dz) -
  \varepsilon(d^2u/dx^2 + d^2u/dy^2 + d^2u/dz^2)$, with $du/dx + dv/dy + dw/dz = 0$. This is
  equation (1) with $\nu = \varepsilon/\rho$. The fluid is "incompressible" from the start. Thus no
  bulk term comes in, and $\varepsilon$ is one constant for the fluid that does not depend on the
  temperature.
- §III, the wall. A second constant $E$ comes from the action of the wall's molecules on the
  fluid's. It gives the slip condition $E u + \varepsilon\,du/dz = 0$ at a wall normal to $z$.
- §III, the constant of the wall. "The value of the constant $E$ must vary according to the nature
  of the bodies with which the fluid is in contact."
- §III, what the wall bears on. Navier's wall slips. The no-slip condition in Fefferman's statement
  on a bounded domain is a different choice.
- §IV, pipes. Navier solves rectangular and circular pipes by series. The motion "approaches
  continually" a steady state that does not depend on the initial state.
- §IV, very small pipes. For them, $U = \tfrac{\rho g\zeta}{E\alpha}\tfrac{R}{2}$. The mean
  velocity "is then sensibly independent of the mutual action of the parts of the fluid, that is to
  say of what one ordinarily calls the cohesion or the viscosity of the fluid". It depends almost
  only on the adherence to the wall. Navier claims agreement with Girard's capillary experiments.
- §IV, temperature. From Girard's copper tubes at about 12 °C, $E/\rho \approx 0.0023$ (metre,
  second).
- §IV, the wall and temperature. "The experiments show that the action of the wall on the fluid
  generally diminishes as the temperature rises."
- §IV, nitrate of potash. In glass, water with nitrate of potash runs slower than pure water below
  250 degrees, and faster above.
- §IV, chemical action. "one conceives in fact that the rise of temperature can determine, in
  certain cases, a beginning of chemical action".
- §IV, what temperature bears on. Navier records from experiment that the constants change with
  temperature, and keeps them constant in his equations. Bears on Proposition 3 and the viscosity
  row.
- §IV, mercury. Mercury in glass, which it does not wet, stops at a certain head. Bears on the row
  for viscosity with pressure.
- §IV, the resistance of the wall. "the resistance arising from sliding on the wall ... is
  dependent, like the friction of solid bodies, on the intensity of the pressure".
- §IV, canals. The ratio of mean to surface velocity runs from $4/\pi^2 = 0.405$ to $2/\pi = 0.637$
  with the shape. The canals do not reach Du Buat's $0.8$.
- §IV, linear motion. "It results from the new theory exposed in this Memoir that the supposition
  of a linear motion is not proper to represent completely the phenomena of this motion, except in
  the cases where the diameter of the pipes is very small."
- §IV, what linear motion bears on. This is the paper that introduces the viscous term. In it,
  Navier says that his equations with linear motion do not represent flow in pipes and canals of
  ordinary size.

What changes. The research paper's sentence that "the papers of Navier and of Stokes ... were not
read" no longer holds for either. The research paper now cites Navier in
`theory/theory/millennium/chapters/chapter_discarded_terms.tex`. Navier's own text gives the
research paper and the workbook three things to cite.

First, the fluid is molecules, and the continuum is a sum over them. Second, linear friction is a
principle that he takes: "we take for principle". Third, the constants of friction and adherence
change with temperature in the experiments that he cites, but his equations hold them fixed. The
section on Gibbs below reads the first texts of vector analysis.

## Gibbs, *Elements of Vector Analysis* (New Haven, 1881--1884)

"Arranged for the use of students in physics", marked "not published", from the archive.org scan
`elementsvectora00gibb`, read from its optical text layer, 88 pages. The symbols of the scan do not
survive, but the words do, and the notes follow them.

- Preface. The analysis is "such as are familiar under a slightly different form to students of
  quaternions".
- Preface, the notation. Gibbs does not need "the conception of the quaternion". He needs only "a
  suitable notation for those relations between vectors, or between vectors and scalars, which
  seem most important".
- Chapter I, Nos. 1 to 41. Vectors, the direct product (the scalar product) and the skew product
  (the cross product), triple products, reciprocal systems of vectors, linear equations in a
  vector.
- Chapter II, Nos. 50 to 54. The derivative $\nabla u$ of a scalar function of position, with the
  direction of most rapid increase; for a vector function $\omega$, $\nabla\cdot\omega$ is its
  divergence and $\nabla\times\omega$ its curl. No. 55: the divergence is "the rate of decrease of
  the density" of a substance whose flux is $\omega$, per unit volume, independent of the axes.
- Nos. 57 to 61. The surface integral of a vector over a closed surface equals the volume integral
  of its divergence. The line integral around a closed line equals the surface integral of its
  curl. The research paper's Proposition 1 uses these identities, here as Gibbs states them.
- Nos. 70 to 72. $\nabla\cdot\nabla$, the Laplacian. "$-\nabla\cdot\nabla u$, where $a$ is any
  infinitesimal scalar, evidently represents the excess of the value of the scalar function $u$ at
  the point considered above the average of its values at six points at the following vector
  distances".
- Nos. 70 to 72, Maxwell's name. "Maxwell has called $-\nabla\cdot\nabla u$ the concentration of
  $u$ ... which is proportioned to the excess of the average value of the function in an
  infinitesimal spherical surface above the value at the center."
- Nos. 70 to 72, what the Laplacian bears on. Bears on the averaged-fluid chapter. Read in the words
  of the text that named it, the viscous term $\nu\Delta u$ is an excess. It is the excess of the
  average of the velocity on a small sphere over its value at the center. The term that the equation keeps is
  itself an average.
- Nos. 73 to 77. Integration by parts; Green's theorem and its generalization "due to Thomson".
- Nos. 78 to 90. Uniqueness theorems: if $\nabla u = 0$ in a continuous space, $u$ is constant.
  Conditions at the surfaces that bound the space and at infinite distances fix a function from its
  divergence and curl. Then the minimum theorems of Thomson.
- Nos. 91 to 104. Potentials, Newtonians, Laplacians and Maxwellians as operators. No. 98 splits
  each vector function with a definite potential into a solenoidal and an irrotational part, in
  one way only.
- Nos. 91 to 104, the one way. "there is only one way in which a vector function of position in
  space having a definite potential can be thus divided".
- Nos. 91 to 104, what the split bears on. The Leray projector and the research paper's
  Proposition 12 rest on this decomposition. "In space" means all of space. Gibbs needs the
  potential to be "definite": the function must decay at infinite distances.
- No. 100. Infinite values on surfaces, lines or points can give finite amounts to a volume
  integral.
- No. 100, such cases. "such cases are easily treated by substituting for the surface, line, or
  point, a very thin shell, or filament, or a solid very small in all dimensions, within which the
  function may be supposed to have a very large value."
- Chapter III, Nos. 105 to 121. Linear vector functions and dyadics: "any linear vector function
  may be expressed by means of a dyadic". The rate of strain $D$ and the stress $\sigma$ of the
  research paper are dyadics in this sense.
- Nos. 135 to 158. Each self-conjugate dyadic is $ai i + bjj + ckk$ on three perpendicular axes.
  Each dyadic splits into a self-conjugate part and a rotation part (No. 137).
- Nos. 135 to 158, "Rotations and Strains". A pure strain is a right tensor. Each homogeneous strain
  is a pure strain and a rotation (number 150). This is the split of $\nabla u$ into the rate of
  strain $D$ and the spin, which Stokes made in his article 2, in Gibbs's notation.
- Chapter IV, No. 159. For a vector function, $\nabla\omega$ is a dyadic, "the nine differential
  coefficients of the three components". Nos. 164 and 165 extend the integral theorems to dyadics.
- Chapter V. The exponential, sine and cosine of a dyadic. No. 185: "a flux which is a linear
  function of the position-vector is called a homogeneous-strain-flux".
- Note on bivector analysis. Complex vectors. For "a circular bivector", $r\cdot r = 0$ with
  $r \ne 0$. Thus $r\cdot r = 0$ does not give $r = 0$, "as in the analysis of real vectors".

What changes. The research paper said that no reader read the first texts of vector analysis. A
reader has now read Gibbs's *Elements*, and the research paper cites it in
`theory/theory/millennium/chapters/chapter_discarded_terms.tex`. Heaviside's text is still not
obtained.

Two things bear on the research paper. First, in Gibbs's words, the Laplacian of the viscous term
is an excess over an average on a small sphere. Second, the split into solenoidal and irrotational
parts is unique only on all of space, with decay at infinity. That is the setting with no box.

## Stokes, Trans. Camb. Phil. Soc. 8 (1845) 287--319

*On the theories of the internal friction of fluids in motion, and of the equilibrium and motion of
elastic solids*, read 14 April 1845. The text is the reprint in *Mathematical and Physical Papers*,
volume I (Cambridge, 1880), pages 75--129, from the archive.org scan `mathphyspapers01stokrich`. A
reader read the optical text layer. The words survive it, but the equations do not. The notes take
the equations from the words around them.

- Opening. The common equations rest on "the fundamental hypothesis that the mutual action of two
  adjacent elements of the fluid is normal to the surface which separates them".
- Opening, tangential action. "There is a whole class of motions of which the common theory takes
  no cognizance whatever, namely, those which depend on the tangential action." Take a ball
  pendulum in water. The common theory gives a constant arc, but observation shows that the arc
  diminishes.
- Opening, footnote. "The same equations have also been obtained by Navier in the case of an
  incompressible fluid (Mém. de l'Académie, t. vi. p. 389), but his principles differ from mine
  still more than do Poisson's."
- Opening, what the footnote bears on. Stokes reached the equations by a different route, and not
  from Navier.
- Introduction. Cauchy's equations for elastic solids are the same as Stokes's, "except that he has
  not considered the effect of the heat developed by sudden compression."
<!-- docs-check: quoting -->
- Art. 1. "If we suppose a fluid to be made up of ultimate molecules, it is easy to see that these
  molecules must, in general, move among one another in an irregular manner, through spaces
  comparable with the distances between them, when the fluid is in motion. But since there is no
  doubt that the distance between two adjacent molecules is quite insensible, we may neglect the
  irregular part of the velocity, compared with the common velocity with which all the molecules in
  the neighborhood of the one considered are moving. Or, we may consider the mean velocity of the
  molecules in the neighborhood of the one considered, apart from the velocity due to the
  irregular motion. It is this regular velocity which I shall understand by the velocity of a fluid
  at any point."
<!-- docs-check: end quoting -->
- Art. 1, what the velocity bears on. Bears directly on the averaged-fluid chapter and Proposition
  8. The author of the equation defines its velocity as a mean over molecules, and neglects the
  irregular part.
- Art. 1, the forces. The molecular forces are "sensible only at insensible distances", in a state
  of "relative equilibrium". The principle: the excess of pressure over the equilibrium pressure
  depends only on the relative motion near the point.
- Art. 2. The instantaneous motion of an element is a translation, a rotation, a uniform dilatation
  and two motions of shift. The axes of extension are the roots $e', e'', e'''$ of a cubic.
- Art. 3. "The change of density and temperature about the point P is to be neglected" in the
  search for the form of the pressure.
- Art. 3, the hypothesis of starts. Linearity in the rates of strain comes from the "hypothesis of
  starts". Continuous forces take the place of impulsive molecular displacements, over a time
  $\tau$.
- Art. 3, the time. The time $\tau$ is "so short that all summations with respect to such intervals
  of time may be replaced without sensible error by integrations".
- Art. 3, an assumption. Stokes states that the effects of shift and of dilatation "are
  superimposed". He adds: "it must be taken as an additional assumption, and not a matter of
  absolute demonstration". Bears on the research paper's thesis. The linear stress law is an
  assumption, and its author names it so.
- Art. 3, the bulk term $\kappa$. "We may at once put $K = 0$ if we assume that in the case of a
  uniform motion of dilatation the pressure at any instant depends only on the actual density and
  temperature at that instant, and not on the rate at which the former changes with the time."
- Art. 3, the density. "In most cases to which it would be interesting to apply the theory of the
  friction of fluids the density of the fluid is either constant, or may without sensible error be
  regarded as constant, or else changes slowly with the time."
- Art. 3, experiment. "if theory and experiment should in such cases agree, the experiments must
  not be regarded as confirming that part of the theory which relates to supposing K to be equal
  to zero."
- Art. 3, what the bulk term bears on. Bears on the bulk viscosity row (Holmes, Parker and Povey).
  Stokes dropped the bulk viscosity by an assumption. He says that agreement with experiment does
  not test that assumption.
- Art. 5. "As it is quite useless to consider cases of the utmost degree of generality, I shall
  suppose the fluid to be homogeneous, and of a uniform temperature throughout, except in so far
  as the temperature may be raised by sudden compression in the case of small vibrations. Hence in
  equations (10) $\mu$ may be supposed to be constant as far as regards the temperature; for, in the
  case of small vibrations, the terms introduced by supposing it to vary with the temperature would
  involve the square of the velocity, which is supposed to be neglected."
- Art. 5, what the temperature bears on. Bears directly on Proposition 3 of the research paper.
  Stokes names here the term $2\mu'(T)D\nabla T$, and he drops it as quadratic in the velocity, for
  small vibrations. The research paper's thesis is that someone dropped the term, and that it is
  not zero, and that thesis now has its source. The bound that made the drop correct is a small
  velocity, and the velocity of the forced construction has no bound.
- Art. 5, the pressure. "If we suppose $\mu$ to be independent of the pressure also": Du Buat's
  experiments on pipes and canals show that the total retardation "is not increased by increasing
  the pressure".
- Art. 5, water. "I shall therefore suppose that for water, and by analogy for other incompressible
  fluids, $\mu$ is independent of the pressure."
- Art. 5, what the pressure bears on. Bears on the row for viscosity with pressure. Stokes dropped
  it on Du Buat's evidence, and for other fluids by analogy.
- Art. 5, the uses. The equations are "applicable to the determination of the motion of water in
  pipes and canals, to the calculation of the effect of friction on the motions of tides and waves,
  and such questions". For very small motion, Stokes neglects the square of the velocity.
- Art. 6. Free surface conditions (15). Stokes neglects capillary attraction, and gives its term.
- Art. 6, the solid wall. Stokes first assumed no slip, and his pipe formulae "did not at all agree"
  with Bossut and Du Buat. Poisson's conditions did no better.
- Art. 6, friction at the wall. At the wall, "the tangential force varies nearly as the square of
  the velocity with which the fluid flows past the surface of a solid, at least when the velocity is
  not very small".
- Art. 6, small velocities. For small velocities, he supposes "that the total friction varies as
  the first power of the velocity". Du Buat found the water at a pipe's wall at rest below a mean
  velocity of about an inch a second.
- Art. 6, what the wall bears on. Bears on the open entry "Friction is not linear, anywhere". Stokes
  reports from experiment that friction at a wall varies as the square of the velocity, except at
  small speeds. He gives roughness as the cause, and eddies in a later note.
- Art. 6, the later note (1880). "By friction that the eddies die away, and the kinetic energy of
  the mass is converted into molecular kinetic energy, that is, heat."
- Art. 6, what the note bears on. Bears on Proposition 4 and the energy balance. Stokes names the
  dissipated energy as heat, which equation (1) does not carry.
- Art. 6, the conditions at a solid. "The most interesting questions connected with this subject
  require for their solution a knowledge of the conditions which must be satisfied at the surface
  of a solid in contact with the fluid, which, except perhaps in case of very small motions, are
  unknown."
- Art. 7, sound. Plane waves, with the temperature changes of compression kept through the ratio of
  specific heats (20).
- Art. 7, the tangential force. "the effect of the tangential force is to make the intensity of the
  sound diminish as the time increases, and to render the velocity of propagation less than what it
  would otherwise be."
- Art. 7, no test yet. Neither effect can yet have a test, "as we do not possess any means of
  measuring the intensity of sound".
- Art. 8. Take fluid between two coaxial cylinders that turn at constant rates. Its velocity is
  $q = Ar + C/r$ (23). Newton's Principia, Book II, Proposition 51, gets the wrong law, because he
  balanced force and not moment.
- Art. 8, a sphere. A sphere that turns in an infinite fluid cannot drive a motion in annuli alone:
  "from the excess of centrifugal force in the neighborhood of the equator of the revolving sphere
  the particles in that part will recede from the sphere, and approach it again in the neighborhood
  of the poles, and this circulating motion will be combined with a motion about the axis."
- Art. 8, what the sphere bears on. Bears on I7 and I8. A turning body throws the fluid outward at
  its equator. That is the source's statement of the author's "imparts mass outward".
- Art. 8, the proposed experiment. Turn two cylinders in opposite directions. "if the inner were
  made to revolve too fast, the fluid near it would have a tendency to fly outwards in consequence
  of the centrifugal force, and eddies would be produced."
- Art. 8, the instability. Here Stokes states the instability that later took the names of Taylor
  and Couette.
- Art. 9. Pipe and canal flow. For a round pipe, the profile is parabolic once the wall velocity
  $U$ is given.
- Section II, Arts. 10 to 12. Lagrange's proof that a velocity potential persists is not
  admissible, because $u, v, w$ need not expand in powers of $t$. Cauchy's proof is sound. Stokes
  gives a new one, by a lemma on differential inequalities.
- Section II, a false principle. "It appears to me to be sometimes assumed as a principle that two
  variables, functions of another, $t$, are proved to be equal for all values of $t$ when it is
  shewn that they are equal for a certain value of $t$, and that whenever they are equal for the
  same value of $t$ their increments for the same increment of $t$ are ultimately equal ... a
  conclusion manifestly false."
- Section II, what the principle bears on. Bears on the research paper's thesis about rules that
  people carry over with no proof. Stokes names a principle of his own time as false.
- Art. 14. Take a small element "suddenly solidified". It moves with translation alone, or with
  rotation as well, as $u\,dx + v\,dy + w\,dz$ is or is not an exact differential.
- Section III, Art. 15. Elastic solids by the same method, with two constants $A$, $B$. Cauchy's
  equations agree, "except that he has not considered the effect of the heat developed by sudden
  compression". Stokes keeps that heat through $m$, the ratio of specific heats, for rapid
  vibration.
- Section IV, Art. 17. Poisson supposes ultimate molecules that act along lines between centers. He
  neglects "the irregular part of the force exerted by a hemisphere of the medium on a molecule in
  the centre of its base". That gives one constant ($A = 5B$) for solids, which Stokes calls "very
  questionable" for solids.
- Art. 18. Poisson's fluid moves as a solid for a short time $\tau$, and then rearranges. As
  $\tau \to 0$, his equations reduce to Stokes's (12) when $K = 0$. "Poisson himself has not made
  this reduction of his equations."
- Art. 19. For India rubber, the cubical compressibility by the one-constant theory "would turn out
  comparable with that of a gas". Oersted's direct experiments give compressibilities for solids
  20 or 30 times smaller than Poisson's theory. Bears on the thesis. A theory with one constant,
  where the material has two, gives answers off by an order of magnitude.
- Art. 21. Two types of elasticity: of volume and of form. "There seems no line of demarcation
  between a solid and a viscous fluid".
- Art. 21, gravity. The distinction depends on gravity, compared with the cohesive forces: "what on
  the Earth is a soft solid might, if carried to the Sun, and retained at the same temperature, be
  a viscous fluid".
- Art. 21, water and ether. "Some experiments which have been made on the sudden conversion of
  water and ether into vapor, when enclosed in strong vessels and exposed to high temperatures, go
  towards breaking down the distinction between liquids and gases."
- Art. 21, what the vessels bear on. Bears on I9. Water in a strong vessel at high temperature is
  the vessel that grows gems. The source names it as the place where liquid and gas stop being
  distinct.
- Art. 21, continuity. "According to the law of continuity, then, we should expect the property of
  elasticity to run through the whole series ... it may become insensible, or else may be masked by
  some other more conspicuous property."
- Art. 21, tension. A fluid "admits of a finite, but exceedingly small amount of constraint before
  it will be relieved from its state of tension by its molecules assuming new positions of
  equilibrium".
- Art. 21, where the equations hold. "Should it be otherwise, equations (8) and (12) will not be
  true, or only approximately true."
- Art. 21, what the tension bears on. Bears on the fluid-tension analogy. Stokes holds that a fluid
  carries a small tension of form before its molecules rearrange. His equations hold only where
  that tension is insensible.

What changes. Three sentences of this source answer the research paper's "no account is given of
who dropped which term". They do not say who. They are the reasons that the author of the equation
states, and they belong beside the propositions that they bear on.

For Proposition 3, Stokes holds $\mu$ constant in temperature, since the terms "would involve the
square of the velocity, which is supposed to be neglected". For the row for
viscosity with pressure, Stokes holds $\mu$ independent of pressure on Du Buat's pipe experiments,
"and by analogy for other incompressible fluids". For the row for bulk viscosity, Stokes assumes
$K = 0$, and agreement with experiment "must not be regarded as confirming" it.

Art. 1 defines the velocity of the equation as the mean velocity of the molecules, with the
irregular part neglected. Proposition 8 and the averaged-fluid chapter rest on that. The research
paper said that nobody read the papers of Stokes. That sentence changes for Stokes, and the
research paper now cites him in `theory/theory/millennium/chapters/chapter_discarded_terms.tex`.

## OpenAI, *Finite time blowup for Navier-Stokes* (2026), the forced construction

A reader read the text layer of the PDF, 166 pages, extracted with its layout kept and blank lines
dropped. Symbols survive, but fractions and superscripts break across lines. A note that rests on an
exponent says whether a reader checked it on the rendered page. A reader checked the quotes against
the text of the PDF that bibliography.tex names.

- Abstract and Theorem 1.1. Take any $\nu > 0$. There are a force $f \in C_c^\infty(\mathbb{R}^3
  \times (0,\infty))$, a compact $K$, and smooth $u, p$ on $\mathbb{R}^3 \times [0,1)$. They have
  zero initial velocity, support in $K$, bounded kinetic energy, and $\limsup \|u\|_{L^\infty} =
  \infty$ as $t \uparrow 1$. This establishes alternative (C) of Fefferman's statement. By compact
  support, it also establishes (D) on $\mathbb{T}^3$ (Corollary 10.6).
- Section 1.1. Leray (1934) built global weak solutions of finite energy, with an energy
  inequality. The prior work that the paper cites: Tao's averaged equation, and Buckmaster and
  Vicol. Also Albritton, Brué and Colombo: forced Leray--Hopf solutions that are not unique, with a
  force in $L^1_tL^2_x$ that is singular at the initial time. Last, Córdoba and Martínez-Zoroa:
  forced Euler and hypodissipative blowup.
- Section 2. "For any incompressible flow $u$ and pressure $p$, we can always define the external
  force $f$ to be the residual in (1.1). The Navier--Stokes equations then hold by construction.
  The challenge is to choose a flow that blows up while this residual remains smooth."
- Section 2, what it bears on. Bears on the research paper's statement that the force is a
  residual. The source says so in these words.
- Section 2.1. A self-similar core, of radius $\ell_r \asymp \tau^{1/2}$ and height
  $\ell_z \asymp \tau^{1/2-h}$, with $0 < h < 1/100$, and a volume of order $\tau^{3/2-h}$. Then
  $|u_\theta|, |u_z| \asymp \tau^{-1/2-h}$ and $|u_r| = O(\tau^{-1/2})$. The kinetic energy of the
  core is of order $\tau^{1/2-3h}$. Also $\mathrm{Re}_\theta \asymp \tau^{-h} \to \infty$ and
  $\mathrm{Re}_r = O(1)$. These agree with the research paper's figures.
- Section 2.1, the angular momentum. "In the actual core, viscosity transports angular momentum
  outwards." Inflow carries angular momentum inward and spins the core up, and axial outflow
  carries it away.
- Section 2.1, what it bears on. Bears on I7 and I8, on the stirrer and angular momentum. The core
  of the source is a stirred column, and viscosity pushes its spin outward.
- Section 2.2. The residual of the background "becomes unbounded as $t \uparrow 1$, so it cannot
  serve as the smooth external force".
- Section 2.2, the pulses. The construction adds oscillatory pulses on rings, so that "the fluid's
  own motion supplies the missing momentum transport". Also, "these internal forces redistribute
  momentum within the fluid".
- Section 2.2, the seed. "An exponentially small external force seeds each pulse; the background
  shear supplies its subsequent growth." The pulses grow from the shear, and then viscosity damps
  them.
- Section 2.2, what it bears on. Bears on I1 and the seiche analogy. The construction aligns two
  families of waves, so that their averaged fluxes supply a stress. That is energy aligned by
  design.
- Section 2.3. Outside the annulus, the flow is purely azimuthal, and solves the radial heat
  equation exactly: "the heat exterior". A smooth cutoff ends it at a fixed radius.
- Section 3. The change of scale $u_\nu(x,t) = \sqrt\nu\, u(x/\sqrt\nu, t)$,
  $p_\nu = \nu p(x/\sqrt\nu, t)$, $f_\nu = \sqrt\nu f(x/\sqrt\nu, t)$. Under it, "the singular
  time is unchanged", which (10.22)--(10.23) verify. The research paper states the same.
- Section 3.1. Similarity coordinates $\tau = q(1-\eta^2)$, $z = q^D\eta$, $X = r^2/(2q)$, with
  $A = (1+h)/2$ and $D = 1-h$. The core is "a time-dependent region in space; its boundary is
  determined by fixed similarity coordinates."
- Section 3.2. The annular stress $T$ must be "nonzero precisely in the annulus". It must lie in the
  interior of a cone, which two covariance vectors $v_1, v_2$ generate. A radial oscillation of
  phase $N\log X$ enforces this "admissible stress cone condition" (Proposition C.2).
- Section 3.3. The pulse amplitude is $A_{\rm wave} \asymp q^{-1/2-h/2}$, and the wavelength
  $\ell_{\rm wave} \asymp q^{1/2+h/2}$. The construction chooses the amplitudes, phases and cutoffs.
  Supports in an auxiliary torus variable $Y$ keep the pulses apart.
- Section 3.4. The stage decay is $\sigma_j = 1/5 + j/10 \to \infty$. A residual is "flat" as
  $q \downarrow 0$ if every derivative is $O(q^N)$ for every $N$. The construction removes the
  residual stage by stage, until the residual is flat at the singular point.
- Theorem 3.1. There are constants $0 < h < 1/100$, $q_* > 0$, $0 < X_a < X_{\rm ext} < \infty$,
  and smooth fields on $\{0 < q < q_*\}$. First, $u = \mathrm{curl}\,A + Be_\theta$. Each derivative
  is bounded on compact subsets with $q \ge c$. Each derivative of the residual is $O(q^N)$ for each
  $N$ as $q \downarrow 0$ (3.4).
- Theorem 3.1, the exterior and the growth. The residual is zero for $X \ge X_{\rm ext}$. There the
  field is the heat exterior $K = r^{-1-2h}H_{\rm ext}(\tau/r^2)$ (3.5). The growth at a fixed
  similarity point is $u_\theta = \tau^{-A}(\varepsilon_\theta + O(\tau^{2h}))$ (3.6). The paper
  states that the constants exist, and does not give their numbers, as the research paper says.
- Section 3.5. Cutoffs $\chi_X\chi_t$ with compact support multiply the fields, which are then
  curled and extended by zero. For $t < 1$, $f := R(u,p)$, the residual. Near $(0,1)$ the cutoffs
  equal one, and $f$ is the local residual, flat there.
- Section 3.5, the core. The core has a volume of order $\tau^{3/2-h}$, with
  $E_{\rm core} \asymp \tau^{1/2-3h}$ and $D_{\rm core} \asymp \tau^{-1/2-3h}$. Since $h < 1/6$,
  $\int_0^{\tau_0} \tau^{-1/2-3h}\,d\tau < \infty$. These agree with Proposition 5 of the research
  paper.
- Section 3.5, last step. Lemma 10.5: take any smooth solution with the same force, zero initial
  datum and bounded kinetic energy. It must agree with $u$ on $[0,T]$, $T < 1$, and it cannot exist
  past $t = 1$. The research paper's Leray paragraph rests on this step of uniqueness.
- Section 3.6. "All profile choices are fixed before $q \downarrow 0$. Constants may depend on
  those choices and on the stated derivative order, but are independent of the concentration
  scale."
- Table 1 and Section 4 opening. A guide to about 80 symbols. Section 4 builds the profiles
  $E, U, \Pi$ in similarity variables. The leading tangential residual is then minus the
  cylindrical divergence of a stress $T_0$, which is zero near the axis and in the exterior.
- Section 4.1. The construction chooses the profiles. Incompressibility and the radial balance then
  fix $V_0$ and $\Pi$ (4.7).
- Section 4.1, the other terms. "The remaining radial terms, and axial viscosity relative to radial
  viscosity in the tangential equations, carry an additional factor at least $q^{2h}$". They go to
  the residual.
- Section 4.2, Lemma 4.4. Five cumulative radial integrals, $(M, I, J, S, C_p)$. Take two profiles
  that agree beyond a joining radius and share these integrals. They give the same pressure,
  radial velocity and stress there.
- Section 4.3, Lemma 4.5. The admissible stress cone: with $t_s = -b_s/a$ and $v_s = a(1+t_s^2)$,
  the conditions are $a > 0$, $v_s > 2$, $P_c > v_s$, $(v_s-2)J_c^2 < 2(P_c-v_s)^2$.
- Theorem 4.6. Take a fixed $h \in (0, 1/100)$, $\lambda > 0$, $C > 1$, $0 < X_a < X_b$, and
  profiles with these properties. They are smooth, and analytic near the axis. The pressure is zero
  at radial infinity: $\Pi(X,\eta) = -\int_X^\infty E^2/(2x)\,dx$.
- Theorem 4.6, the stress. $T_0$ is zero for $X \le X_a$ and $X \ge X_b$, and not zero inside. The
  cone condition holds with a margin $\kappa < 2$, with the edge bounds $|T_0| \ge c\zeta$. The
  four moments $M = J = S = 0$ at infinity. The exterior is $E = c_\infty X^{-A}H(2d/X)$, "the
  exact radial heat solution".
- Theorem 4.6, the constants. "All constants in the theorem depend only on the fixed profile choices
  and, for the derivative bounds, on the derivative order. They are independent of physical $q$."
- Section 4.4 to 4.6, Lemmas 4.7 to 4.11, Proposition 4.10. The construction inverts moment
  matrices, and Rolle's theorem gives the determinant a fixed sign. It prepares the exterior with
  $T_d = e^{M_d} + 10$, $P_* > e^{T_d}$, $X_R = 110(CP_*)^{10}$, and joins the inner profile.
- Section 4.4 to 4.6, the shear. A periodic radial shear of phase $N\log X$ restores the cone where
  it fails, with errors $O(1/N)$. The choices run from large to small in a fixed order, and each
  constant is a fixed number, chosen once. This is bookkeeping, with no physical content past what
  the outline says.
- Section 5, opening. The construction corrects the axial viscosity and the remaining radial terms
  in powers of $q^{2h}$. "The resulting coefficient sequence is the formal expansion (5.1):
  convergence of the unmodified infinite series is not asserted."
- Section 5, the sum. Lemma 5.4 sums the expansion with cutoffs instead. The construction does not
  claim that the expansion converges, and does not need it to.
- Section 5.1, Lemma 5.1. Each order is a linear system near the axis. Picard iteration solves it,
  with analytic dependence on $\eta$. "the radial interval is independent of the coefficient norms
  at later orders".
- Section 5.2, Lemma 5.2. At each order, the construction solves for five bump coefficients. Five
  moments are then zero, and the stress stays inside $[X_-, X_+]$ or $[X_-, X_b]$. The
  perturbation of the axial velocity must sit beyond the leading one, "for the pressure support".
- Section 5.2, Step 5, (5.22). Near the outer edge, $|T_1| \le Ce^{-4/\delta_b}\delta_b^{-3}$. The
  stress is flat at both edges of the annulus.
- Proposition 5.3. Each finite truncation $U[N]$ has a residual $O(q^{h(N+1)-K_m})$ after $m$
  derivatives. The loss $K_m$ does not depend on $N$.
- Lemma 5.4. The cutoff $\chi(c_n q)$, with $c_n \to \infty$, multiplies the $n$-th term. The
  cutoffs act on vector potentials before the curl. The sum stays divergence-free. On any compact
  set with $q$ bounded below, only finitely many terms remain. The residual is $O(q^N)$ for every
  $N$ (5.36).
- Proposition 5.5. The background $(u_B, p_B)$ is smooth for $q > 0$ and divergence-free. Its
  residual is $-(\partial_r + 2/r)T_{\rm phys,\theta}e_\theta - (\partial_r + 1/r)T_{\rm phys,z}e_z
  + E_B$, with $E_B$ flat. The exterior is the exact heat field (5.44).
- Section 6. A periodic variable $Y \in \mathbb{T}^2$, at $Y = v_r r + v_t t$, keeps each wave in
  its place, so that "distinct waves do not produce additional quadratic interactions".
- Section 6, the charts. Dyadic charts at $Q = 2^{-\ell}$, $\varepsilon = Q^h$. Lattice directions
  with $|v\cdot n| \ge c/(1+|n|)$ for integer $n \ne 0$ (6.7). A squared partition of unity on
  each band, with rectangles of mesh $S^{-3}$.
- Lemmas 6.1 to 6.3, Proposition 6.6. A greedy coloring chooses the centers on the auxiliary torus.
  The enlarged rectangles of labels that interact are then disjoint. Cross products of distinct
  labels are zero after evaluation. The coefficient classes $M_\alpha$, $W_\alpha$, $S_\alpha$ are
  closed under products, sums and the normalized derivatives.
- Section 7, opening. "Their principal linearized evolution must also agree with the background
  shear and viscous diffusion." The background shear and the viscosity set a linear amplitude
  equation.
- Section 7, opening, the phases. "We choose phases for which the homogeneous solution $t^h_\sigma$
  in Lemma 7.4 grows and then decays." Its Gaussian bound makes the solution exponentially small
  near both ends of the interval.
- Section 7.1. The carrier wave number is $k = \varepsilon^{-1/2}$. A reader checked it on the
  rendered page: $k = \lceil\varepsilon^{-1/2}\rceil$. Then $\varepsilon k^2$ is of order one, and
  "viscosity remains in the leading amplitude equation".
- Section 7.1, the phase. The shear $g$ turns the pulse phase along the pulse coordinate
  $v \in [0, L_s]$, with $L_s = 2r_0 S$.
- Lemma 7.1, (7.10). Reference rates of growth and decay $\pm\lambda$, with
  $\lambda(v) = \lambda_0\sqrt{1+s(v)^2}$. The damping is $d = \varepsilon k^2|n_\Phi|^2$.
- Section 7.2, (7.12). The envelope is $P(v) = \exp\int_{L_s/2}^v (\lambda(w) - d_{\rm ref}(w))\,dw$.
  Growth is more than damping before the midpoint, and less after it, (7.16):
  $e^{-C(v-L_s/2)^2/L_s} \le P(v) \le e^{-c(v-L_s/2)^2/L_s}$.
- Lemma 7.4, (7.22). The energy identity $\tfrac12\frac{d}{dv}|t|^2 = -g\cdot(\Pi_{\rm tr}
  (t_\theta, t_z)) - \varepsilon k^2|n_\Phi|^2|t|^2$: "The first term gives energy exchange with the
  base shear; the second gives viscous dissipation."
- Lemma 7.4, what it bears on. Bears on I1, energy aligned, and on the research paper's Proposition
  5. Here the viscous dissipation is the same term of constant viscosity, and the shear supplies
  the energy that it dissipates. Nothing in the construction lets heat or a variable
  viscosity into this balance.
- Proposition 7.5. The squared amplitudes are $y = H^{-1}T_{0,\star}$, positive by the cone
  condition. The covariance of the two pulse families is $C(W_0) = \varepsilon T_{0,\star}$
  (7.26). Two waves, each with zero angular mean, together give the stress that the core needs.
- Proposition 7.6. A linear right inverse of the covariance prescribes signed stress increments.
- Section 7.4, Lemma 7.7. The curl of a vector potential makes the wave exactly divergence-free.
  The remainder $r_m$ is one power smaller.
- (7.40). The temporal cutoff $\psi$ leaves a remainder with a factor $S^{C}e^{-cS}$. In physical
  variables that is $O(q^N)$ for every $N$: the tails of the cutoff are flat.
- Corollary 7.8. Add a wave increment to a field that already holds earlier corrections. The
  covariance changes by the prescribed $\Sigma$, plus three remainders, each smaller by a power of
  $\varepsilon$. This holds "without any positivity condition on an accumulated stress".
- Section 8. Pressure, tangential stresses and divergence-free mean velocities, in the active
  shell, correct the angular mean of the residual. Two radial integrals must be zero (8.2): the
  moment of angular momentum and the axial flux.
- Section 8, the lemmas. Lemma 8.2 gives a radial primitive with compact support. Its cutoff
  remainder is flat when a weighted mean is zero. Proposition 8.3: corrections of pressure and
  axial velocity. Proposition 8.4 and Corollary 8.5: bump stresses cancel three integral defects,
  $P$, $J_\theta$ and $J_z$.
- Section 8, the auxiliary time. Lemma 8.6: a Fourier multiplier with the Diophantine bound (6.7)
  inverts the fast derivative in auxiliary time, on fields of zero mean.
- Lemma 8.7. Five fixed bump profiles solve the five moment constraints, by the inverse of two
  Vandermonde matrices.
- Lemma 8.7, the inverse. "the inverse may deteriorate as $\lambda \downarrow 0$; no uniformity in
  that limit is required."
- Section 9 opening. "Each correction introduces new nonlinear errors, so we need a decay
  improvement after a complete cycle of corrections." Here $\kappa_s = 10^{-5}$.
- Proposition 9.1, (9.2). A table gives the gains of each linear term. The derivatives of the
  viscous amplitude gain $1 - 2\kappa_s$, and the viscous angular connection gains $1/2$. The
  viscous terms are the Laplacian of constant viscosity throughout.
- Proposition 9.3, (9.3). At each stage the residual splits as $R = G[j] + F[j]$. $G$ is the
  supported oscillatory sources, and $F$ is a flat remainder, with $|F[j]|_m \le C_{j,m,N}q^N$ for
  every $N$.
- Definition 9.4, (9.8) to (9.10). The bounds of stage $j$: $G_\gamma \in W_{B_j}$, mean residuals
  in $M_{C_j}$, and defects in $S_{C_j}$, with $\sigma_j = 1/5 + j/10$, $B_j = 1/2+\sigma_j$ and
  $C_j = 1 + \sigma_j$. The two integrals of angular momentum and axial flux are exactly zero.
  Proposition 9.5: the initial state has $B_0 = 0.7$ and $C_0 = 1.2$.
- Proposition 9.6. One cycle of four corrections raises every order by $1/10$. The four are the
  amplitude, the stress, the temporal mean, and the moments of five equations. The inequalities
  close with margins of $0.1$ or more, with $B \ge 0.7$ and $\kappa_s = 10^{-5}$.
- Lemma 9.7. One domain $0 < q < q_{\rm big}$ serves every stage. A directed acyclic graph of the
  finite construction tracks the derivative counts. Lemma 9.8: the increment of stage $j$ is
  $O(q^{hj/10 - \ell_m})$, with $\ell_m = 2A + (m+1)(1 + 3h/2)$ independent of $j$.
- Proposition 9.9. A sum with cutoffs gives $u_{\rm loc} = \mathrm{curl}\,A + Be_\theta$, smooth
  and divergence-free, with the residual $O(q^N)$ for every $N$ (9.20). Outside a fixed
  $X_{\rm ext}$, the field is the exterior heat field $K = r^{-1-2h}H_{\rm ext}(\tau/r^2)$, and
  the residual is zero.
- Proposition 9.9, Step 5. It confirms the growth
  $u_\theta(\sqrt{2X_{\rm in}\tau}, 0, 0, 1-\tau) = \tau^{-A}(\varepsilon_0 + O(\tau^{2h}))$. This
  closes Theorem 3.1.
- Section 10 opening. The construction needs zero initial data, compact support, and a force in
  $C_c^\infty$. A change of scale then gives any positive viscosity, and the periodic construction
  (Corollary 10.6).
- Section 10, the task. "we must give it zero initial datum and compact spatial support, while
  making its momentum residual the restriction of a force in $C_c^\infty$".
- Proposition 10.1, (10.5). $u = \mathrm{curl}(cA) + cB e_\theta$, $p = c\,p_{\rm loc}$, with a
  spatial cutoff $\chi_X$ and a temporal cutoff $\chi_t$ that is zero for $t$ near $0$. "For $0 \le
  t < 1$ we define $f = R(u,p) = \partial_t u + (u\cdot\nabla)u - \Delta u + \nabla p$."
- Proposition 10.1, the divergence. Its divergence gives
  $-\Delta p = \sum\partial_i\partial_j(u_iu_j) - \mathrm{div}\,f$: "the force may have nonzero
  divergence." Bears on Proposition 12 of the research paper, the pressure Poisson equation. The
  source states it with the force term in it.
- Lemma 10.2, (10.9). Near $(0,1)$, $|\partial_x^\alpha\partial_t^j f(x,t)| \le
  C(\tau + |z|^{1/D})^N$ for every $N$. All derivatives of $f$ have limits $F_j$ as $t \uparrow 1$,
  and these are zero at the origin. The research paper reads this statement from Figure 6: the
  force is zero to every order at the singular point.
- Lemma 10.3, (10.11). A sum of Borel type, $\sum_j \chi_0(b_j\sigma)\sigma^jF_j(x)/j!$, continues
  the force past $t = 1$, with support in $K \times [0,2]$. The construction chooses the force
  after $t = 1$, and no fluid sets it.
- Lemma 10.4, (10.13). $\|u(t)\|_2^2 + 2\int_0^t\|\nabla u\|_2^2 \le F(t)^2$ with
  $F(t) = \int_0^t\|f\|_2$: bounded kinetic energy and finite total dissipation on $[0,1)$.
- Lemma 10.5. Uniqueness among smooth solutions with bounded kinetic energy and pressure growth of
  any rate. The proof identifies the pressure by Riesz transforms, and uses a local energy estimate.
- Proof of Theorem 1.1, (10.21) to (10.23). $u_\theta(x_\tau, 1-\tau) = \tau^{-A}(\varepsilon_0 +
  O(\tau^{2h})) \to \infty$ along $x_\tau = (\sqrt{2X_{\rm in}\tau}, 0, 0)$. Under the change of
  scale, $\|u_\nu(t)\|_2^2 = \nu^{5/2}\|u(t)\|_2^2$ and
  $\nu\int\|\nabla u_\nu\|_2^2 = \nu^{5/2}\int\|\nabla u\|_2^2$. This confirms the research paper's
  statement that the time does not change.
- Proof of Theorem 1.1, the energy factor. The factor $\nu^{5/2}$ is new to the notes. For water,
  $\nu \approx 10^{-6}$. Thus the energy of the flow after the change of scale is $10^{-15}$ times
  that at viscosity one. Its support is $\sqrt\nu = 10^{-3}$ times as wide.
- Proof of Theorem 1.1, what it bears on. Bears on I9. At the viscosity of water, the construction
  is a thousandth the size of the one at viscosity one, in whatever units that one has.
- Corollary 10.6. The periodic construction puts copies $\lambda u(\lambda x, \lambda^2(t-t_0))$ at
  every lattice point of $\mathbb{R}^3/\mathbb{Z}^3$, with disjoint supports. The periodic box holds
  the solution on all of space as translates, and adds nothing to it.
- Corollary 10.6, what it bears on. Bears on Proposition 6 of the research paper. In this
  construction, as there, the box loses nothing, because the fluid already fits in one cell.
- Appendix A. The outer profile. Vandermonde-type moment matrices (Lemma A.1), and a contraction for
  quadratic moment equations (Lemma A.2). A schedule of radial intervals, fixed in the order (A.6).
  An axial pulse, with its amplitude the root of (A.19) on $[0.9, 1.2]$. The pressure datum (Lemma
  A.5), and the cone inequalities on the outer interval, (A.24) to (A.31).
- Lemma A.6, (A.32) to (A.37). The exterior is the exact radial heat flow of the swirl,
  $K(r,t) = c_\infty s^{-A}H(2t/s)$, with $s = r^2/2$. Here $H(Z) = \Gamma(a_K)^{-1}\int_0^\infty
  e^{-v}v^{a_K-1}(1+Zv)^{-h}\,dv$. $K$ solves $\partial_tK = (\partial_{rr} + r^{-1}\partial_r -
  r^{-2})K$ exactly, and $K_r < 0$.
- Lemma A.6, the word heat. The heat equation here is that of the velocity, and not of the
  temperature. In the source, "heat" names the diffusion of the swirl by viscosity.
- Proposition A.10, (A.48) to (A.51). At the outer edge of the annulus, the stress goes to zero as
  $e^{-4/\delta^2}\delta^{-3}$, and its direction goes to $(1, 0)$, purely angular.
- Appendix B. The inner profile near the axis is analytic. A contraction builds it in a weighted
  coefficient space $B_\rho$ (B.4). The comparison function is
  $f_0(z) = \sum(-z/2)^\alpha/(\alpha!(\alpha+1))$, with $f_0(z) \ge 0.265$ on $[0, 4.1]$ (B.11).
  Proposition B.2: an analytic axis profile with zero leading residual stress on $0 \le Y \le 4.1$.
- Appendix C. A periodic loop of shears with a prescribed mean, at a high radial frequency
  $N\log X$, restores the strict cone. The profile changes by $O(N^{-1})$, and five bumps restore
  the moments exactly (Proposition C.2). Proposition C.3 closes Theorem 4.6.
- References. The paper cites Navier, *Mémoire sur les lois du mouvement des fluides*, Mém. Acad.
  Sci. Inst. France 6 (1827) 389--440, presented 18 March 1822, Gallica ark:/12148/bd6t54644559x;
  Stokes, *On the theories of the internal friction of fluids in motion*, Trans. Camb. Phil. Soc. 8
  (1845) 287--319, doi:10.1017/CBO9780511702242.005; Leray, Acta Math. 63 (1934) 193--248,
  doi:10.1007/BF02547354; Euler, *Principes généraux du mouvement des fluides* (1757); Caffarelli,
  Kohn and Nirenberg (1982); Escauriaza, Seregin and Šverák (2003); Tao (2016).

What changes. The research paper's figures for the construction all stand. The force is the
residual, and it is flat at the singular point. The constants exist, and the paper does not give
their numbers. The change of scale keeps the singular time, and the core quantities scale as
stated.

A reader has now read the proof of Theorem 1.1 through, at the level of its statements, its order of
choices and its closing estimates. The reader followed the technical bounds of Sections 6 to 9 and
the appendices, but did not check them line by line. Nothing read bears against the proof. Three
things are new, and bear on the workbook:

1. The construction is a stirred column. Inflow spins the core up. Viscosity carries the angular
   momentum outward, and axial outflow carries it away. I7 and I8 describe the same transport.
2. The construction aligns two families of pulses that oscillate. Each grows from the shear, and then
   viscosity damps it. Their averaged fluxes supply the stress that the core needs. The energy comes
   from the shear, and the term of constant viscosity dissipates it (7.22). This is energy aligned
   by design, which bears on I1 and the seiche.
3. At the viscosity of water, the construction is $\sqrt\nu \approx 10^{-3}$ times the size of the
   one at viscosity one. It holds $\nu^{5/2} \approx 10^{-15}$ times its energy. Can a gem vessel
   supply it? That depends on the size of the one at viscosity one. The paper fixes that size only
   through constants that exist. This bears on I9 and leaves it open.

## Gruntfest and Becker, *Mechanics of Deformation and Fracture*, NASA contract NASw-708 (1964)

Final report, General Electric Re-entry Systems Department, July 1964, NTRS 19650001075. Read
from page images of the scan for report pages 5 to 22 and the bibliography, and from the text
layer for the abstract and introduction.

- Abstract. "Instabilities due to regenerative thermal feedback are shown to severely limit the
  range of shear rates or shear stresses for which steady flows are possible. A new instability
  mode for the flow with constant average velocity gradient is described which may be connected
  with the effectiveness of lubricants. Possible relationships of the heating effect to the
  stability of laminar flows and cavitation in liquids are mentioned."
- Introduction. "The laws of thermodynamics teach that the flow of fluids is never exactly
  isothermal."
- Introduction, cavitation. "The connection with cavitation might be related to the strong
  dependence of vapor pressures on temperature."
- The model. Plane Couette flow of a Newtonian liquid whose viscosity falls exponentially with
  temperature, $\eta = \eta_0 e^{-a(T - T_0)}$, with $a$ near $E_A/RT_0^2$. Take the reduced
  temperature $\varphi = a(T - T_0)$ and the reduced stress $\Psi = a\sigma_0^2\ell^2/(k\eta_0)$.
  The energy balance with the heat of shear is then $\Psi(\sigma/\sigma_0)^2 e^\varphi =
  \partial\varphi/\partial\tau - \partial^2\varphi/\partial\xi^2$.
- Constant stress, adiabatic: the temperature becomes unbounded at the reduced time $1/\Psi$.
  Constant stress between isothermal walls: no steady flow when the reduced temperature on the
  center plane exceeds 1.187; the largest $\Psi$ for steady flow is 3.52.
- Constant boundary velocity between isothermal walls. The steady solution gives
  $(a\eta_0/k)(V^2/8) = e^{\varphi_c} - 1$. With $\varphi_c \le 1.187$ this bounds the velocity for
  steady flow, $V_m = 4.27\,(k/(a\eta_0))^{1/2}$, and the bound does not depend on the gap. For
  organic liquids at one poise and $a = 0.08$ per kelvin they give about 600 cm/s. Near $V_m$ the
  apparent viscosity differs from $\eta_0$ by a factor of 2.27.
- The instability with no steady state. Here "the velocity gradient tends to rise in the center and
  fall near the walls". That "could account for the low drag on lubricated bearings". The center
  temperature rises when the walls get colder. Gases become more viscous as they get hotter, and
  for them the same argument puts the gradient at the boundaries.
- The last remarks. "in the case of air and water, the temperature gradients necessary for the
  onset of convection may be lower than those required for the development of discernible changes
  in viscosity."
- Reference 2 is Gruntfest, *Thermal feedback in liquid flow*, Trans. Soc. Rheology 7 (1963)
  195--207.

Water, evaluated with the IAPWS values at $20\,^\circ$C and atmospheric pressure ($k = 0.5980$
W/(m K), $\mu = 1.0016$ mPa s, $a = 0.0245$ per kelvin):

- $V_m = 666$ m/s. The center plane then stands at $48.5$ K above the walls, near $68\,^\circ$C,
  where the vapor pressure is $0.029$ MPa. $V_m$ is $6.04\,U^*$, with $U^*$ the 110 m/s of the
  scaling estimate of the first workbook chapter, since $V_m^2 = 8(e^{1.187} - 1)k/(a\mu)$ and
  $U^{*2} = k/(2a\mu)$.
- The steady center rise is 0.06 K at 17 m/s, 2.5 K at 110 m/s and 44 K at 618 m/s.
- The exponential law overstates the fall in water: at $68\,^\circ$C it gives $0.31$ mPa s, and
  IAPWS gives $0.41$.
- The limit $\varphi_c \le 1.187$ comes over from the case of constant stress. When the walls move
  at a fixed speed, the steady problem has one solution at every speed. Then
  $V^2 = 8\int_{T_0}^{T_c} k/\mu\,dT$ for any $\mu(T)$ and $k(T)$, and the gap does not matter.
  The wall stress peaks at 1.187, and above it the stress falls as $V$ rises.
- With the IAPWS $\mu(T)$ and $k(T)$ at atmospheric pressure, the middle of the layer is at
  $20.06\,^\circ$C at 17 m/s. It is at $68.5\,^\circ$C at 643 m/s and $99.9\,^\circ$C at 956 m/s.

What changes.

1. I13, first half. This source has the runaway for a fixed stress. Above the peak stress there is
   no steady flow, and the shear gathers in the center. For walls at a fixed speed, the steady
   layer exists at every speed. Its wall stress peaks at 666 m/s. The vapor is not in this source.
2. The scaling estimate of the first workbook chapter. $U^*$ is where the dropped term is on a par
   with the kept one; the wall stress peaks at six times $U^*$. Both are far above the 10 to 17 m/s
   at which the forced construction in water cavitates (Duraiswami).
3. Navier's slip. Gruntfest's lower wall gradient is the same effect as the slip at a wall. Equation
   (1) sets that slip to zero. Here heat gives it, and not a layer of vapor.

## Berry, Vakarelski, Chan and Thoroddsen, arXiv:1612.08335v2

*Navier slip model of drag reduction by Leidenfrost vapor layers.* A reader read all of it from the
text layer, and read Figure 1 from the page image. A reader checked the quotes against the paper's
LaTeX source of v2 from arXiv.

- Abstract. "Recent experiments found that a hot solid sphere that is able to sustain a stable
  Leidenfrost vapor layer in a liquid exhibits significant drag reduction during free fall."
- Abstract, the viscosity ratio. "Measurements based on liquids of different viscosities show that
  onset of the drag crisis depends on the viscosity ratio of the vapor to the liquid."
- Introduction. For a no-slip sphere at Reynolds numbers $10^3$ to $4\times10^5$ the drag
  coefficient is near 0.4, and near $5\times10^5$ it drops to near 0.1, the drag crisis. A
  free-slip sphere follows $C_D \approx (48/\mathrm{Re})(1 - 2.2/\sqrt{\mathrm{Re}})$ and does not
  separate; such a sphere "has yet to be realised".
- The vapor layer. On a sphere of a centimeter, the layer is of order hundreds of micrometers. Its
  thickness is uncertain: "estimated to be in the range of 50 - 200 µm". In the experiments that
  they compare with, it is $150 \pm 50$ µm.
- Figure 1, measured. Hot spheres above the Leidenfrost temperature in free fall, against spheres
  at room temperature in the same liquids. In water at $95\,^\circ$C ($\mu_L = 0.3$ mPa s), the
  figure gives a drag coefficient near 0.25 at $\mathrm{Re} \approx 10^5$. It gives near 0.15 at
  $2$ to $3\times10^5$, against 0.4 to 0.5 with no vapor layer. In the fluorocarbon PP3 it
  falls to near 0.07. The vapor viscosity is "$\sim 1.2\times10^{-2}$ mPa s for all liquids
  presented."
- The model is Navier's slip condition at the sphere with slip length $s$. At low Reynolds number
  the literature gives $s \approx (\mu_L/\mu_V)\,\delta_V$, with $\delta_V$ the thickness of the
  vapor layer.
- Conclusion. "The presence of a finite tangential velocity on the surface of the sphere enables
  the flow to resist the adverse pressure gradient for longer, delaying flow separation."
- Conclusion, the slip length. At moderate to high Reynolds number, the slip length depends on
  $\mu_L/\mu_V$, "but does not follow the form suggested by low Re flow analysis."

What changes.

1. I13, second half. A vapor layer between water and a moving sphere lowers the measured drag
   coefficient. It falls to between a half and a third of its value with no layer.
2. I13, what the source does not test. The heat of the sphere makes the vapor, and the body on it
   is a solid. The author claims that water rides water on steam that their shear makes. This
   source does not test that claim.
3. Navier's slip. At a wall, Navier wrote a tangential velocity proportional to the wall stress.
   These authors use that condition as the model for the vapor layer. Equation (1), with the
   no-slip condition, sets that velocity to zero. The vapor layer is a case where it is not zero,
   and the drag shows it.

## Braeck, Podladchikov and Medvedev, arXiv:0805.3292v2

*Spontaneous dissipation of elastic energy by self-localizing thermal runaway.* A reader read all
of it from the text layer, and checked the quotes against the paper's LaTeX source of v2 from
arXiv.

- Abstract. "Thermal runaway instability induced by material softening due to shear heating
  represents a potential mechanism for mechanical failure of viscoelastic solids."
- Abstract, the onset. The onset "is controlled by only two dimensionless combinations of physical
  parameters."
- Abstract, the diffusion. Thermal diffusion "leads to continuous and extreme localization of the
  strain and temperature profiles in space".
- The model is a Maxwell slab between clamped walls, kept at the background temperature. It has an
  Arrhenius viscosity, $\eta = A^{-1}e^{E/RT}\tau^{1-n}$, and an energy equation with the heat of
  shear. A slightly warmer central zone of width $h$ starts it.
- Adiabatic case: runaway above a critical stress $\tau_c$, and the temperature rise is the stored
  elastic energy spread over the central zone, $\Delta T_{\max} = \tau_0^2 L/(2GCh)$.
- With diffusion: the critical stress grows with the ratio of relaxation time to diffusion time,
  and for that ratio below one $\tau_c$ stands.
- Two types of runaway. The first is adiabatic, and uniform across the zone. In the second, the
  band narrows to well below $h$ by itself, and the peak temperature is above the adiabatic
  estimate.
- The lower stress. "The self-localizing failure modes occur at lower values of the shear stress
  compared to the adiabatic modes."
- Discussion. The model "does not include corrections due to effects of melting, although melting
  of the material near the shear band may be possible."
- Introduction, the evidence. The introduction cites melted rock along shear faults, and drops on
  the fracture surfaces of metallic glasses, as evidence of the heat.

What changes. I13, first half. This source reports the runaway again, here in solids, and the band
narrows as it goes. The phase change that it reaches is the melt. The source reports the melt as
evidence, and leaves it out of the model. Nothing here is water or vapor.

## Zamansky and Ham, Center for Turbulence Research Annual Research Briefs 2013, 47--60

*Modelization of cavitation in shear flows.* Read in full from the text layer.

- Section 1. In diesel injectors, "the sudden fuel acceleration in the injector causes a dramatic
  drop in static pressure and generation of an intense shear".
- Section 1, the criterion. After Joseph, the liquid breaks where the largest principal stress
  passes the threshold, $T_{11} + p_c > 0$. The pressure alone does not decide it. "Such a
  criterion can account for stress-induced cavitation."
- Section 1, the experiments. In the experiments of Mauger and others, "cavitation inception occurs
  in the shear layers between the recirculation zones and the bulk of flow, and not at the inlet
  corner where the average pressure is minimal."
- Section 3. A barotropic tabulated state equation.
- Section 3, the heat. "heat effects such as viscous heating and modification of the local
  thermodynamic properties of the fluid are neglected, although they can affect the cavitation".
- Section 4. A stochastic model of vapor production, which the largest principal stress drives. The
  impurities enter as disorder in a random-field Ising model.
- Section 4.4. "The cavitation inception (S > 0), which is roughly connected to the location of
  the maximum stress, is seen to occur in the shear layer at the channel inlet, in the vortices
  resulting from the destabilization of the shear layer."

What changes. I13 and its addition. Inception is in the shear layer between two regions of flow,
and not where the mean pressure is least. The stress places it. The stress includes the shear,
which equation (1) carries and the pressure alone does not.

## Brandao and Mahesh, CAV2021, 11th International Symposium on Cavitation

*LES of cavitating shear layer.* Read in full from the text layer.

- Abstract. The study looks at inception in the shear layer behind a backward-facing step.
- Abstract, where inception occurs. "inception occurs inside the core of the streamwise
  stretched/contracted vortical structures along the shear layer in axial positions around 67% of
  the reattachment point, which is in good agreement with experiments."
- Section 3. Low pressure and vapor do not come together at once.
- Section 3, the time. "Low pressure regions need to be sustained for some amount of time to allow
  for the growth of vapor to more visible sizes."
- Section 3, O'Hern. After O'Hern, inception is "in the stretched streamwise vortices, indicating
  that the lowest values of pressure are likely to be in the core of these vortices".

What changes. I13 expects that the steam sheet and the cavitation of the core are one event, where
the pressure is near the vapor pressure. This source places the onset in the cores of stretched
vortices within the shear layer.

## Pimenova and Goldobin, arXiv:1407.4725v2, Eur. Phys. J. E (2014) 108

*Boiling of the interface between two immiscible liquids below the bulk boiling temperatures of
both components.* A reader read all of it from the text layer, and checked the quotes against the
paper's LaTeX source of v2 from arXiv.

- Abstract. "An intense vapour formation at such a direct contact is possible below the bulk
  boiling points of both components, meaning an effective decrease of the boiling temperature of
  the system."
- Section 1. The authors explain it by the fact that "boiling occurs at the interface between two
  liquids, but not in their bulk". Each liquid evaporates into the vapor layer between them.
- Section 1, the vapor pressure. The vapor pressure in the layer is the sum of the two. The layer
  grows when the sum passes the atmospheric pressure, and either alone does not. The authors give
  this as the reason that water "is forbidden for usage when one needs to stop fire of inflammable
  organic liquids".
- Section 2, demonstrations. A layer of white spirit over water, set alight. At first there is
  only evaporation at the surface. Then the authors see "rare vapour bubbles rising from the white
  spirit--water interface".
- Section 2, the bulk. "The bulk boiling of water does not occur, meaning the interface temperature
  is below the bulk boiling points of both liquids."
- Section 2, n-heptane. With n-heptane over water, there is first one center of vapor formation at
  the interface, then many lanes of bubbles.
- Table 1. Water boils at 373.15 K and n-heptane at 371.58 K; their interface boils at 351.71 K,
  78.56 °C.
- Section 5. A thin vapor layer grows between the liquids, and buoyancy breaks it away as bubbles.
  In a stratified system, the breakaway is a Rayleigh--Taylor instability of an extremely thin
  vapor layer between two liquids, which Appendix C treats. At breakaway the layer is of order
  $10^{-5}$ to $10^{-4}$ m. Bubble diameters of about 3 mm match the demonstration.

What changes. The author's addition to I13, the chemical difference. Vapor forms at the boundary
between two liquids that differ, at a lower temperature than in either one alone. The source holds
a thin vapor layer between two liquids as the first stage.

## Pfeiffer, Shahrooz, Tortora, Casciola, Holman, Salomir, Meloni and Ohl, arXiv:2306.01571v1

*Heterogeneous cavitation from atomically smooth liquid--liquid interfaces.* A reader read all of it
from the text layer, and checked the quotes against the paper's LaTeX source of v1 from arXiv.

- Abstract. "Here, we present the finding of a so far unreported nucleation site, namely the
  atomically smooth interface between two immiscible liquids. The non-polar liquid of the two has
  a higher gas solubility and acts upon pressure reduction as a gas reservoir that accumulates at
  the interface."
- Background. Few experiments reach the cavitation threshold of water that classical nucleation
  theory predicts. "Most experiments however suffer from a considerably lower threshold".
- Experiment. A Lamb-type wave puts tension on a gap of 3 to 5 µm of water. The water holds
  droplets of a perfluorocarbon. The authors find that "bubbles are mostly nucleated along the
  PFC/water interface". A droplet can nucleate more than once, and the process does not use it up.
- Simulation. Water and perfluorocarbon slabs, with dissolved nitrogen at $-20$ MPa. The nitrogen
  gathers at the interface, and the two liquids separate there. At 1 bar, "no gas bubbles are
  formed in the PFC bulk".
- Conclusion. Nucleation at the interface needs two things: a liquid of high gas solubility, and
  its interface with a second liquid that does not mix with it.
- Conclusion, any such liquid. "not only PFC droplets can induce cavitation, but any liquid
  immiscible with water that has also a high gas solubility."

What changes. The author's addition to I13, the chemical and dissolved-gas difference. Under
tension the vapor or gas starts at the boundary between two liquids, and not in the bulk of either.

## Maquet, Darbois-Texier, Duchesne, Brandenbourger, Dorbolo, Sobac, Rednikov and Colinet, arXiv:1603.05821v2

*Leidenfrost drops on a heated liquid pool.* A reader read all of it from the text layer, and
checked the quotes against the paper's LaTeX source of v2 from arXiv.

- Abstract. The authors show that "a volatile liquid drop placed at the surface of a non-volatile
  liquid pool warmer than the boiling point of the drop can experience a Leidenfrost effect even
  for vanishingly small superheats."
- Section III A. Ethanol over silicone oil. The drop levitates on its vapor once the pool is above
  78 °C. The drops are "highly mobile". On aluminum, the Leidenfrost point of ethanol is near
  158 °C.
- Section III A, the superheat. "Observing the Leidenfrost effect for a superheat as low as
  ΔT = 1°C is a feat that is never seen on a solid substrate".
- Section III B. For a 1.2 mm drop on a pool at 118 °C, the vapor film is 57 µm at the center and
  18 µm at the neck.
- Section IV B. The authors saw no Leidenfrost drop on oils of viscosity above 150 mPa s. They
  relate it to convection in the pool that keeps the surface warm.
- Conclusion. The authors showed that "over a pool, a Leidenfrost state is possible as soon as the
  liquid of the pool is just hotter than the drop boiling point, with no apparent Leidenfrost
  threshold".
- Conclusion, the roughness. "This is at least partly due to the fact that a liquid substrate has
  no roughness unlike the solid ones."

What changes. I13, both halves and the addition. One liquid rides another on a cushion of vapor. It
is mobile, at a step in temperature and composition between them, with a superheat near one kelvin.
Here heat drives it, and not shear.

## Koplik and Banavar, arXiv:cond-mat/0508612v2

*Slip, immiscibility and boundary conditions at the liquid-liquid interface.* A reader read all of
it from the text layer, and checked the quotes against the paper's LaTeX source of v2 from arXiv.

- Abstract. "When the total liquid density near the interface drops significantly compared to the
  bulk values, the tangential velocity varies very rapidly there, and would appear discontinuous
  at continuum resolution. The value of this apparent slip is given by a Navier boundary
  condition."
- Introduction. "It is difficult to imagine how two intermixed dense liquids could maintain
  distinct molecular speeds".
- Introduction, where the argument fails. That argument "might fail when interfacial mixing is
  poor and the molecules of different species are spatially separated."
- Introduction, the evidence. For simple liquids, the authors know of no measurement or systematic
  computation of slip between liquids. For polymer melts there is indirect and direct evidence.
- Method. Molecular dynamics of Couette and Poiseuille flow, with two layers of Lennard-Jones
  chains. $A_{12}$ sets the attraction between unlike atoms. At $A_{12} = 0$ the liquids do not
  mix. The Lorentz--Berthelot value, $A_{12} = 0.97$, makes them partly mix.
- Results, the miscible case. Here the density varies monotonically across the interface, and the
  velocity is continuous.
- Results, the immiscible case. Here the density dips at the interface, by $\Delta = 0.66$ of the
  mean in the main example. The velocity changes so fast there that, at continuum resolution, it is
  a slip.
- Results, the Navier condition. The slip is the Navier condition $\Delta u = \kappa S$. For each
  pair of liquids, $\kappa$ is "approximately constant". It is "independent of the flow
  configuration and the value of the driving force."
- Interaction strength. With $A_{12} = 0.2$ to $0.8$, "the apparent slip and the density dip were
  found to decrease roughly linearly to zero from their values at $A_{12}=0$".
- Size. In argon units, $\kappa \approx 10^{-5}$ m/(Pa s). That is "a value three orders of
  magnitude larger than observed or inferred in polymer melts". The authors suggest that their
  interactions may be too repulsive.
- Size, other simulations. Other simulations that they cite report a density dip at the
  water/octane interface, and none at the water/carbon tetrachloride interface.

What changes. I14. The velocity jump at the interface between two liquids grows as the attraction
between unlike molecules weakens. It goes to zero as the liquids mix. The jump sits where the
density dips: the two liquids hold apart at the interface. In that gap, I13's addition and I15 put
a vapor film.

## Komuro, Sukumaran, Sugimoto and Koyama, Rheologica Acta 53 (2014) 23--30

*Slip at the interface between immiscible polymer melts I: method to measure slip.* Open access,
doi:10.1007/s00397-013-0742-2. A reader read all of it from the text layer.

- Introduction. "Typically, two chemically different polymers are immiscible, and the distinct
  phases are separated by interfaces. At the interface between two phases, the chemically
  different chains are likely to be weakly entangled. If entanglements are the main source of
  adhesion between the two components, then poor interfacial adhesion can be expected at the
  interface."
- Introduction, the slip. As the stress at the interface rises, "one of the phases might slip with
  respect to the other."
- Method. Polypropylene with a thin sheath of polystyrene, of nearly equal viscosity, goes through
  capillaries of three diameters at 230 °C. A modified Mooney method gives the slip velocity at the
  interface. The deviation from no slip checks it.
- Results. Slip at the interface starts above a critical interfacial stress. The stresses "are
  significantly lower than the shear stress necessary for the onset of wall slip", near $10^5$ Pa.
- Results, the power law. The slip velocity is a power of the interfacial stress. The exponent is
  near 3 at low stress, and near 2 above about $2\times10^4$ Pa. Their slip velocities are two to
  three times those that others measured at 200 °C. They give temperature as the cause.

What changes. I14. Two liquids, unlike enough not to mix, slip on each other. The source measures
it, at a lower stress than either needs to slip on a wall. The source does not vary how unlike the
two are.

## Hutli and Nedeljković, FME Transactions 35 (2007) 113--119

*Investigation of a submerged cavitating jet ...: Part one, the phenomenon, detection
technique and sono-luminescence.* A reader read all of it from the text layer.

- The rig. Water goes through nozzles of 0.4 to 0.6 mm into a chamber of water, at up to 450 bar
  upstream and 1 to 5 bar downstream. The water temperature stays within 1 °C.
- The rig, the cases. In the cases shown, the jet leaves at 147 to 191 m/s, with cavitation
  numbers from 0.0063 to 0.025.
- Introduction, from the work it reviews. "The inception bubbles grew intensively in the shear
  layer and developed into cloudlike coherent structures". Also, "the instabilities of the shear
  layer caused the cloud cavitation structures to break off".
- Introduction, the frequency. Soyama and others report that the clouds shed periodically, at 0.5
  to 2 kHz.
- Section 3. The jet shows as white clouds of small bubbles, in clusters along its length. Its
  surface is "like rough surface". Its width, its reach and the number of bubbles grow as the
  downstream pressure falls.
- Section 3, the collapse. "Along the jet path hundred thousands of bubbles are collapsing." Where
  the jet reaches the wall, it spreads over it as rings of bubbles.
- Section 4. Light from bubbles that collapse shows as spots all along the jet, "from its starting
  point until its end". The density of spots falls as the temperature of the water rises.
- Conclusion. "The collapsing of bubbles takes place everywhere in the jet path."

What changes.

1. I15. Water through water at 150 to 190 m/s tears vapor out of the liquid in the shear layer.
2. I15, what forms. Clouds of bubbles form, break off and collapse. No film forms for the two sides
   to slide on.
3. I15, no window. The source reports no window of temperature or composition for it.
4. Propositions 17 and 18. At 156 m/s, the contact heat of Proposition 18 is about 1.4 K.
5. Propositions 17 and 18, the tension. The cavitation numbers of 0.006 to 0.025 put the vapor at
   the pressure that the flow lowers. Tension tears this vapor out, as the propositions expect.
6. I11 and I12. Bubbles that collapse give light in water that only water tears, with no sound
   field.
7. I11 and I12, the temperature. The light dims as the water gets warmer, as Barber and others
   report for single bubbles.
