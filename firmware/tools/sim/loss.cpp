HEAD
int main(int c, char** v) { int from = atoi(v[1]), n = atoi(v[2]); Got g; for (int s = from; s < from + n; s++) { seed_ = s * 7919 + 1; World w; line(w, HOPS); w.run(8000); friends(w, w.u[0], w.u[HOPS - 1], 900000); w.run(20000); w.loss = 0; 
 w.run(300000); w.clear = [](Unit*, Unit*, Wave*, Piece&) { return frac() >= PL; };
 for (int k = 0; k < 8; k++) { Unit *a = w.u[k & 1 ? HOPS - 1 : 0], *b = w.u[k & 1 ? 0 : HOPS - 1]; int before = b->n->nMessages; if (!a->n->sendText(b->n->number, "deer heading your way, north ridge 1")) { puts("nosend"); continue; } double t = T; while (T - t < 900000 && b->n->nMessages == before) w.run(100); printf("DONE 4 %.1f\n", (T - t) / 1000); w.run(20000); } } }
