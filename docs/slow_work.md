# Slow work

What does a roll of a dice come to on average? Rolling it 400 million times takes a second or more, and in the frame
function that would freeze the window. So it runs on another thread, as a job.

<img src="tutorial/slow_work.png" width="576" alt="A progress bar with a stop button while the dice is rolled">

The whole program: [slow_work.c](tutorial/slow_work.c). If you have not made an app yet, start with the
[tutorial](tutorial.md).

## The data

One struct is for the thread, and the app has it next to a pointer to the job:

```c
typedef struct average { /* what the thread works with */
    int sides;
    double result; /* 0: none yet */
} average;

typedef struct app {
    im_job *job; /* NULL while none runs */
    average average;
} app;
```

## The work

A plain function. It says how far it is, and stops when asked:

```c
static void find_average(im_job *job, void *data) {
    average *v = data;
    const int rounds = 400, rolls = 1000000;
    unsigned seed = 1;
    double sum = 0;
    for (int i = 0; i < rounds; i++) {
        if (im_job_stopping(job)) return;
        for (int k = 0; k < rolls; k++) {
            seed = seed * 1664525u + 1013904223u;
            sum += 1 + (seed >> 16) % (unsigned)v->sides;
        }
        im_job_report(job, (double)(i + 1) / rounds);
    }
    v->result = sum / rounds / rolls;
}
```

## The window

One thing while the job runs, another when it does not:

```c
static void frame(ui *u, void *data) {
    app *a = data;
    im_job_done(u, &a->job); /* before im_panel, so it also runs while the panel is collapsed */
    if (!im_panel(u, "average", "Average", 252, 0, UI_TITLE_BUTTONS, 0x61ce3c)) return;
    if (a->job) {
        if (im_icon_button(u, IM_BELOW, "stop", "Stop")) im_job_stop(a->job);
        im_progress(u, IM_RIGHT, IM_FILL, im_job_progress(a->job));
    } else {
        if (im_icon_button(u, IM_BELOW, "dice", "Roll 400 million times")) {
            a->average = (average){.sides = 6};
            im_job_start(u, &a->job, find_average, &a->average);
        }
        if (a->average.result > 0) im_label(u, IM_RIGHT, IM_FILL, UI_text, "Average: %.3f", a->average.result);
    }
}
```

## The one rule

From `im_job_start` until `im_job_done` is true, the data belongs to the thread. The app does not touch `a->average` in that
time, so no locks are needed.

`im_job_done` is true once, in the frame after the thread ended. When something has to happen with the result, put it there:
`if (im_job_done(u, &a->job)) save(a);`
